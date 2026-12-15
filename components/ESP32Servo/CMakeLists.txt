file(GLOB_RECURSE SERVO_SRCS "src/*.cpp" "src/*.c")

idf_component_register(
    SRCS ${SERVO_SRCS}
    INCLUDE_DIRS "src"
    REQUIRES arduino
)