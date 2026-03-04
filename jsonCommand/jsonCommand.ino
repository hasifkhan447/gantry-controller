#include <Arduino.h>
#include <ArduinoJson.h>

enum CmdType {
    CMD_MOVE,
    CMD_HOME,
    CMD_STOP,
    CMD_START,
    CMD_STATUS
};

enum Axis {
    X,
    Y,
    Z,
};

struct posCmdArgs { // Type signature for any cmd that takes positions
    int x; 
    int y;
    int z;
    int step;
};

struct msgArgs { // Type signature for any cmd that acts as a message
};

struct homeArgs { //Type signature for any homing message
    enum Axis axis;
};

struct Command {
    enum CmdType tag; 
    union {
        struct PosCmdArgs;
        struct HomeArgs;
        struct MsgArgs;
    } args;
};

bool parseCommand(const char* json, struct Command* command) {
    StaticJsonDocument<256> doc;
    if (deserializeJson(doc,json) != DeserializationError::Ok) return false;

    const char* cmd = doc["cmd"];

};





void setup() {
    Serial.begin(115200);
}

void loop() {
    Serial.print("Hey\n");
    delay(1000);
}