idf_component_register(
    SRCS "ControlBrazo.cpp"
    INCLUDE_DIRS "."
    REQUIRES arduino ServoMG995 freertos
)