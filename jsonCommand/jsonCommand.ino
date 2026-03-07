#include <Arduino.h>
#include <ArduinoJson.h>


enum CmdType
{
    CMD_MOVE,
    CMD_HOME,
    CMD_STOP,
    CMD_START,
    CMD_STATUS,
    CMD_CHANGE,
    CMD_REMAP
};

enum Axis
{
    AXIS_X,
    AXIS_Y,
    AXIS_Z,
    AXIS_ALL
};

struct PosCmdArgs
{ // Type signature for any cmd that takes positions
    int x;
    int y;
    int z;
};

struct MsgArgs
{ // Type signature for any cmd that acts as a message
};

struct ChangeArgs {
    char setting[32];
    char value[32];
};

struct RemapArgs {
    char axis[10];
    int step;
    int dir;
};

struct State {
    int stepsPerRevolution = 6400; //TODO: Make sure this is valid
    int useSteps = 0;
    int delay = 200; //TODO: Figure out how to mape this to speed
};

struct Submapping { //Mapped to step and dir
    int step;
    int dir;
};

struct Mapping {
    Submapping x {9,6}; //First is step second is dir
    Submapping y {10,7};
    Submapping z {11,8};
};


//TODO: Do something with the state in the move function


struct State gState;
struct Mapping gMapping;

struct HomeArgs
{ // Type signature for any homing message
    enum Axis axis;
};

struct Command
{
    enum CmdType tag;
    union
    {
        struct PosCmdArgs posCmd;
        struct HomeArgs homeArg;
        struct MsgArgs msgArgs;
        struct ChangeArgs changeArgs;
        struct RemapArgs remapArgs;
    } args;
};

StaticJsonDocument<256> doc;
char buffer[256];

bool parseCommand(const char *json, struct Command *command)
{
    StaticJsonDocument<512> doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok)
        return false;
    const char *cmd = doc["cmd"];
    if (!cmd)
        return false;

    if (strcmp(cmd, "move") == 0)
    {
        command->tag = CMD_MOVE;
        command->args.posCmd.x = doc["x"] | 0; // Default args
        command->args.posCmd.y = doc["y"] | 0;
        command->args.posCmd.z = doc["z"] | 0;
    }
    else if (strcmp(cmd, "home") == 0)
    {
        command->tag = CMD_HOME;
        const char *axis = doc["axis"] | "all";
        if (strcmp(axis, "x") == 0)
            command->args.homeArg.axis = AXIS_X;
        else if (strcmp(axis, "y") == 0)
            command->args.homeArg.axis = AXIS_Y;
        else if (strcmp(axis, "z") == 0)
            command->args.homeArg.axis = AXIS_Z;
        else if (strcmp(axis, "all") == 0)
            command->args.homeArg.axis = AXIS_ALL;
    }
    else if (strcmp(cmd, "change") == 0) {
        command->tag = CMD_CHANGE; 
        const char* setting = doc["setting"] | "";
        const char* value = doc["value"] | "";
        strncpy(command->args.changeArgs.setting, setting, 31);
        strncpy(command->args.changeArgs.value, value, 31);

        // Serial.print("DEBUG setting: ");
        // Serial.println(setting);
        // Serial.print("DEBUG value raw type: ");
        // Serial.println(doc["value"].as<String>());


    }
    else if (strcmp(cmd, "remap") == 0) {
        command->tag = CMD_REMAP;
        strncpy(command->args.remapArgs.axis, doc["axis"], 9);
        command->args.remapArgs.step = doc["step"];
        command->args.remapArgs.dir = doc["dir"];
    }
    else if (strcmp(cmd, "stop") == 0) { command->tag = CMD_STOP; }
    else if (strcmp(cmd, "start") == 0) { command->tag = CMD_START; }
    else if (strcmp(cmd, "status") == 0) { command->tag = CMD_STATUS; }
    else { return false; }

    return true;
};

// TODO Implement basic functions to "perform" actions, i.e. stepping forward


void stepAxis(int stepPin, int dirPin, int steps) {
    digitalWrite(dirPin, steps > 0 ? HIGH : LOW);
    delayMicroseconds(50);

    int absSteps = abs(steps);
    for (int i = 0; i < absSteps; ++i) {
        digitalWrite(stepPin, HIGH);
        delayMicroseconds(gState.delay);
        digitalWrite(stepPin, LOW);
        delayMicroseconds(gState.delay);
    }
}

void handleMove(const struct PosCmdArgs *args) {
    int revolutionFactor = (gState.useSteps ? 1 : gState.stepsPerRevolution);
    int xSteps = args->x * revolutionFactor;
    int ySteps = args->y * revolutionFactor;
    int zSteps = args->z * revolutionFactor;

    digitalWrite(gMapping.x.dir, xSteps > 0 ? HIGH : LOW);
    digitalWrite(gMapping.y.dir, ySteps > 0 ? HIGH : LOW);
    digitalWrite(gMapping.z.dir, zSteps > 0 ? HIGH : LOW);
    delayMicroseconds(50);


    // Take the maximum of the steps, and then check whether steps are left, decrement the steps 
    int xAbsSteps = abs(xSteps);
    int yAbsSteps = abs(ySteps);
    int zAbsSteps = abs(zSteps);

    int maxSteps = max(xAbsSteps, yAbsSteps);
    maxSteps = max(maxSteps, zAbsSteps);

    for (int i = 0; i < maxSteps; ++i) {
        if (xAbsSteps > 0) digitalWrite(gMapping.x.step, HIGH);
        if (yAbsSteps > 0) digitalWrite(gMapping.y.step, HIGH);
        if (zAbsSteps > 0) digitalWrite(gMapping.z.step, HIGH);

        delayMicroseconds(gState.delay);

        if (xAbsSteps > 0) { digitalWrite(gMapping.x.step, LOW); xAbsSteps--; }
        if (yAbsSteps > 0) { digitalWrite(gMapping.y.step, LOW); yAbsSteps--; }
        if (zAbsSteps > 0) { digitalWrite(gMapping.z.step, LOW); zAbsSteps--; }

        delayMicroseconds(gState.delay); }


    
    StaticJsonDocument<256> json;
    json["name"] = "Moving";
    json["x"] = args->x;
    json["y"] = args->y;
    json["z"] = args->z;

    serializeJson(json, Serial);
};

void handleHome(const struct HomeArgs *args) {};
void handleStart() {};
void handleStop() {};
void handleStatus() {Serial.print("\{ok?\}");}; // TODO Implement the status
void handleChange(const struct ChangeArgs *args) {
    // Should change and send back the value 
    StaticJsonDocument<512> response;
    // Serial.print("DEBUG handleChange setting: ");
    // Serial.println(args->setting);
    // Serial.print("DEBUG handleChange value: ");
    // Serial.println(args->value);

    //TODO: LMAO change is not working right now

    if (strcmp(args->setting, "stepsPerRevolution") == 0) {
        gState.stepsPerRevolution = atoi(args->value);
    } else if (strcmp(args->setting, "useSteps") == 0) {
        gState.useSteps = atoi(args->value);
    } else if (strcmp(args->setting, "delay") == 0) {
        gState.delay = atoi(args->value);
    }


    response["stepsPerRevolution"] = gState.stepsPerRevolution;
    response["useSteps"] = gState.useSteps;
    response["delay"] = gState.delay;
    serializeJson(response, Serial);
    // When called empty, should send everything back
}; 

void handleRemap(const struct RemapArgs* args) {
    StaticJsonDocument<256> response; 

    if (strcmp(args->axis,"x") == 0) {
        gMapping.x.step = args->step;
        gMapping.x.dir = args->dir;
    } else if (strcmp(args->axis,"y") == 0){
        gMapping.y.step = args->step;
        gMapping.y.dir = args->dir;
    } else if (strcmp(args->axis, "z") == 0) {
        gMapping.z.step = args->step;
        gMapping.z.dir = args->dir;
    }

    response["xStep"] = gMapping.x.step;
    response["xDir"] = gMapping.x.dir;
    response["yStep"] = gMapping.y.step;
    response["yDir"] = gMapping.y.dir;
    response["zStep"] = gMapping.z.step;
    response["zDir"] = gMapping.z.dir;
    serializeJson(response, Serial);
};

void dispatchCommand(const struct Command *command)
{
    switch (command->tag)
    {
    case CMD_MOVE:
    {
        handleMove(&command->args.posCmd);
        break;
    }
    case CMD_HOME:
    {
        handleHome(&command->args.homeArg);
        break;
    }
    case CMD_START:
    {
        handleStart();
        break;
    }
    case CMD_STOP:
    {
        handleStop();
        break;
    }
    case CMD_STATUS:
    {
        handleStatus();
        break;
    }
    case CMD_CHANGE: 
    {
        handleChange(&command->args.changeArgs);
        break;
    }
    case CMD_REMAP:
    {
        handleRemap(&command->args.remapArgs);
        break;
    }
    };
};

void setup()
{
    Serial.begin(115200);
    pinMode(gMapping.x.dir, OUTPUT);
    pinMode(gMapping.x.step, OUTPUT);
    pinMode(gMapping.y.dir, OUTPUT);
    pinMode(gMapping.y.step, OUTPUT);
    pinMode(gMapping.z.dir, OUTPUT);
    pinMode(gMapping.z.step, OUTPUT);
}

void loop()
{
    if (Serial.available())
    {
        String line = Serial.readStringUntil('\n');
        struct Command command;

        if (parseCommand(line.c_str(), &command))
        {
            dispatchCommand(&command);
            // Serial.println("{\"ok\" : \"true\"}");
        }
        else
        {
            Serial.println(String(command.tag));
            Serial.println("{\"ok\" : \"false\", \"err\" : \"parse_error\"}");
        };
    };
};