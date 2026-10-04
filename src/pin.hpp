#pragma once

#define ENUM_LIST_0(n, id) n##0 = (0 | id << 5)
#define ENUM_LIST_1(n, id) ENUM_LIST_0(n, id), n##1 = (1 | id << 5)
#define ENUM_LIST_2(n, id) ENUM_LIST_1(n, id), n##2 = (2 | id << 5)
#define ENUM_LIST_3(n, id) ENUM_LIST_2(n, id), n##3 = (3 | id << 5)
#define ENUM_LIST_4(n, id) ENUM_LIST_3(n, id), n##4 = (4 | id << 5)
#define ENUM_LIST_5(n, id) ENUM_LIST_4(n, id), n##5 = (5 | id << 5)
#define ENUM_LIST_6(n, id) ENUM_LIST_5(n, id), n##6 = (6 | id << 5)
#define ENUM_LIST_7(n, id) ENUM_LIST_6(n, id), n##7 = (7 | id << 5)
#define ENUM_LIST_8(n, id) ENUM_LIST_7(n, id), n##8 = (8 | id << 5)
#define ENUM_LIST_9(n, id) ENUM_LIST_8(n, id), n##9 = (9 | id << 5)
#define ENUM_LIST_10(n, id) ENUM_LIST_9(n, id), n##10 = (10 | id << 5)

#define GLUE(a, b) a##b
#define EVAL(a, b) GLUE(a, b)

#define GENERATE_ENUM_CONSTANTS(N, name, portId) EVAL(ENUM_LIST_, N)(name, portId)

#define DEFINE_PORT(portName, pinCount, portId) \
    GENERATE_ENUM_CONSTANTS(pinCount, portName, portId)


enum class Pin
{
    DEFINE_PORT(PA_, 7, 0),
    DEFINE_PORT(PC_, 7, 1),
    DEFINE_PORT(PD_, 7, 2),
};

enum class PinMode : u8 {
    Input = 0,
    Output10MHz = 0b01,
    Output2Mhz = 0b10,
    Output30MHz = 0b11
};
enum class PinCnf : u8 {
    AnalogInput = 0,
    UniversalPushPullOutput = 0,

    FloatingInput = 0b01,
    UniversalOpenDrainOutput = 0b01,

    WithPullUpAndPullDownModeInput = 0b10,
    AlternativeFunctionPushPullOutput = 0b10,
    AlternativeFunctionOpenDrainOutput = 0b11
};