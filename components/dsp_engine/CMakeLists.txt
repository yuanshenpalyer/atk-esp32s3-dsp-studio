idf_component_register(
    SRCS "src/dsp_engine.c"
    INCLUDE_DIRS "include"
)
component_compile_options(-O3 -ffast-math)
