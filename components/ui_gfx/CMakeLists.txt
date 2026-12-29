idf_component_register(
    SRCS "src/ui_gfx.c"
    INCLUDE_DIRS "include"
    REQUIRES dsp_engine
)
component_compile_options(-O3)
