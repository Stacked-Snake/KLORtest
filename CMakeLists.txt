zephyr_library()
zephyr_library_sources_ifdef(CONFIG_KLOR_OLED src/klor_oled.c src/klor_render.c)
zephyr_library_include_directories(src)
zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)
