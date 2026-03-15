set(src_dirs
         "KEY"
         "LED"
         "UART"
         "WS2812B")
set(include_dirs
        "KEY"
        "LED"
        "UART"
        "WS2812B")
set(requires
        driver 
        espressif__led_strip
) 
idf_component_register(SRC_DIRS "${src_dirs}" INCLUDE_DIRS "${include_dirs}" REQUIRES "${requires}")

component_compile_options(-ffast-math -O3 -Wno-error=format=-Wno-format) 