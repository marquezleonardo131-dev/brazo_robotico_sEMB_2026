set(srcs
    "main.c"
    "sketch.cpp"
)

set(requires
    "bluepad32"
    "bluepad32_arduino"
    "arduino"
    "btstack"
    "ESP32Servo"
    "ServoMG995"
    "ControlBrazo"
    "Rutinas"
)

idf_component_register(
    SRCS "${srcs}"
    INCLUDE_DIRS "."
    REQUIRES "${requires}"
)