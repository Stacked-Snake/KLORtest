/*
 * KLOR OLED driver: talks to the panel through Zephyr's plain display API (no LVGL).
 *   - central half  : layer screen (name of the highest active layer + layer boxes)
 *   - peripheral half: rolling cat
 * Override with CONFIG_KLOR_OLED_MODE (0 auto / 1 layer / 2 cat).
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#if defined(__has_include)
#if __has_include(<zephyr/version.h>)
#include <zephyr/version.h>
#elif __has_include(<version.h>)
#include <version.h>
#endif
#else
#include <version.h>
#endif
#include <zephyr/drivers/display.h>
#include <zephyr/logging/log.h>

#include <zmk/event_manager.h>
#include <zmk/activity.h>
#include <zmk/events/activity_state_changed.h>

#include "klor_render.h"
#include "klor_layer_names.h"

#if !DT_HAS_CHOSEN(zephyr_display)
#error "CONFIG_KLOR_OLED requires a zephyr,display chosen node in Devicetree"
#endif

/* ---- which screen does this half show? ---------------------------------------- */
#if CONFIG_KLOR_OLED_MODE == 1
#define KLOR_SHOW_LAYER 1
#elif CONFIG_KLOR_OLED_MODE == 2
#define KLOR_SHOW_LAYER 0
#elif defined(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) || defined(CONFIG_ZMK_SPLIT_BLE_ROLE_CENTRAL) || !defined(CONFIG_ZMK_SPLIT)
#define KLOR_SHOW_LAYER 1
#else
#define KLOR_SHOW_LAYER 0
#endif

#if KLOR_SHOW_LAYER
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#endif

LOG_MODULE_REGISTER(klor_oled, CONFIG_ZMK_LOG_LEVEL);

#define DISP_NODE DT_CHOSEN(zephyr_display)
#define FB_MAX_BYTES (128 * 64 / 8)

static const struct device *const disp = DEVICE_DT_GET(DISP_NODE);

K_THREAD_STACK_DEFINE(klor_oled_stack, 2048);
static struct k_work_q oled_q;
static struct k_work_delayable frame_work;

static uint8_t fb[FB_MAX_BYTES];
static struct kr_canvas canvas;
static size_t fb_bytes;
static bool ready;
static bool inited;
static bool panel_blanked;
static volatile bool want_blank;
#if !KLOR_SHOW_LAYER
static uint32_t tick;
#endif

static int panel_setup(void)
{
    if (!device_is_ready(disp)) {
        LOG_ERR("display device not ready");
        return -ENODEV;
    }
    struct display_capabilities caps;
    display_get_capabilities(disp, &caps);

    if (!(caps.screen_info & SCREEN_INFO_MONO_VTILED)) {
        LOG_ERR("unsupported display layout (expected vertically tiled mono)");
        return -ENOTSUP;
    }
    fb_bytes = (size_t)caps.x_resolution * caps.y_resolution / 8;
    if (fb_bytes > sizeof(fb) || caps.y_resolution % 8) {
        LOG_ERR("display %ux%u too large for the framebuffer", caps.x_resolution, caps.y_resolution);
        return -ENOMEM;
    }
    /* A lit pixel is a 1 bit unless the panel is wired/configured with inversion. */
    bool lit_is_one = !DT_PROP_OR(DISP_NODE, inversion_on, 0);
#ifdef CONFIG_KLOR_OLED_INVERT
    lit_is_one = !lit_is_one;
#endif
    kr_init(&canvas, fb, caps.x_resolution, caps.y_resolution, CONFIG_KLOR_OLED_ROTATION,
            (caps.screen_info & SCREEN_INFO_MONO_MSB_FIRST) != 0, lit_is_one);
    display_blanking_off(disp);
    panel_blanked = false;
    ready = true;
    LOG_INF("OLED %ux%u ready (%s screen)", caps.x_resolution, caps.y_resolution,
            KLOR_SHOW_LAYER ? "layer" : "cat");
    return 0;
}

static void push_frame(void)
{
    struct display_buffer_descriptor desc = {
        .buf_size = fb_bytes,
        .width = canvas.pw,
        .height = canvas.ph,
        .pitch = canvas.pw,
    };
    display_write(disp, 0, 0, &desc, fb);
}

static void draw(void)
{
#if KLOR_SHOW_LAYER
    const int n = ARRAY_SIZE(klor_layer_names);
    uint32_t mask = 0;
    for (int i = 0; i < n; i++) {
        if (zmk_keymap_layer_active(i)) {
            mask |= BIT(i);
        }
    }
    int hi = zmk_keymap_highest_layer_active();
    kr_draw_layer_screen(&canvas, mask, hi, klor_layer_names, n);
#else
    kr_draw_cat_screen(&canvas, tick++);
#endif
}

static void frame_fn(struct k_work *work)
{
    ARG_UNUSED(work);
    if (!ready && panel_setup() != 0) {
        k_work_reschedule_for_queue(&oled_q, &frame_work, K_SECONDS(2)); /* retry */
        return;
    }
    if (want_blank != panel_blanked) {
        if (want_blank) {
            display_blanking_on(disp);
        } else {
            display_blanking_off(disp);
        }
        panel_blanked = want_blank;
    }
    if (panel_blanked) {
        return; /* idle/sleep: stop drawing until activity resumes */
    }
    draw();
    push_frame();
#if !KLOR_SHOW_LAYER
    k_work_reschedule_for_queue(&oled_q, &frame_work, K_MSEC(1000 / CONFIG_KLOR_OLED_FPS));
#endif
}

static void kick(void)
{
    if (inited) {
        k_work_reschedule_for_queue(&oled_q, &frame_work, K_NO_WAIT);
    }
}

static int klor_oled_event(const zmk_event_t *eh)
{
#if KLOR_SHOW_LAYER
    if (as_zmk_layer_state_changed(eh)) {
        kick();
        return ZMK_EV_EVENT_BUBBLE;
    }
#endif
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);
    if (ev) {
#ifdef CONFIG_KLOR_OLED_BLANK_ON_IDLE
        want_blank = (ev->state != ZMK_ACTIVITY_ACTIVE);
#endif
        kick();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(klor_oled, klor_oled_event);
ZMK_SUBSCRIPTION(klor_oled, zmk_activity_state_changed);
#if KLOR_SHOW_LAYER
ZMK_SUBSCRIPTION(klor_oled, zmk_layer_state_changed);
#endif

/* SYS_INIT callbacks lost their `const struct device *` argument in Zephyr 3.7 */
#if defined(KERNEL_VERSION_NUMBER) && defined(ZEPHYR_VERSION) && (KERNEL_VERSION_NUMBER >= ZEPHYR_VERSION(3, 7, 0))
static int klor_oled_init(void)
#else
static int klor_oled_init(const struct device *unused)
#endif
{
#if !(defined(KERNEL_VERSION_NUMBER) && defined(ZEPHYR_VERSION) && (KERNEL_VERSION_NUMBER >= ZEPHYR_VERSION(3, 7, 0)))
    ARG_UNUSED(unused);
#endif
    k_work_queue_start(&oled_q, klor_oled_stack, K_THREAD_STACK_SIZEOF(klor_oled_stack),
                       K_PRIO_PREEMPT(10), NULL);
    k_thread_name_set(&oled_q.thread, "klor_oled");
    k_work_init_delayable(&frame_work, frame_fn);
    inited = true;
    k_work_schedule_for_queue(&oled_q, &frame_work, K_MSEC(500)); /* let OLED power rail settle */
    return 0;
}

SYS_INIT(klor_oled_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
