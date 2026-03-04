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
    int a;
    int b;
};

struct State {
    int stepsPerRevolution = 1200; //TODO: Make sure this is valid
    int useSteps = 1;
    int delay = 12; //TODO: Figure out how to mape this to speed
};

struct Submapping { //Mapped to a and b
    int a;
    int b;
};

struct Mapping {
    Submapping x {1,2};
    Submapping y {3,4};
    Submapping z {5,6};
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
    StaticJsonDocument<256> doc;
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
        command->args.remapArgs.a = doc["a"];
        command->args.remapArgs.b = doc["b"];
    }
    else if (strcmp(cmd, "stop") == 0) { command->tag = CMD_STOP; }
    else if (strcmp(cmd, "start") == 0) { command->tag = CMD_START; }
    else if (strcmp(cmd, "status") == 0) { command->tag = CMD_STATUS; }
    else { return false; }

    return true;
};

// TODO Implement basic functions to "perform" actions, i.e. stepping forward

void handleMove(const struct PosCmdArgs *args) {
//   for (int i = 0; i < N * stepsPerRevolution; i++) {
//     digitalWrite(stepPin, HIGH);
    
//     // Increased slightly to prevent stalling from a dead stop.
//     // Tune this number down gradually to find the maximum top speed.
//     delayMicroseconds(200); 
    
//     digitalWrite(stepPin, LOW);
//     delayMicroseconds(200); 
    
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
    StaticJsonDocument<256> response;
    // Serial.print("DEBUG handleChange setting: ");
    // Serial.println(args->setting);
    // Serial.print("DEBUG handleChange value: ");
    // Serial.println(args->value);


    if (strcmp(args->setting, "stepsPerRevolution") == 0) {
        gState.stepsPerRevolution = atoi(args->value);
    } else if (strcmp(args->setting, "useSteps") == 0) {
        gState.useSteps = atoi(args->value);
    } else if (strcmp(args->setting, "delay") == 0) {
        gState.delay = atoi(args->value);
    }


    response["stepsPerRevolution"] = gState.stepsPerRevolution;
    response["useSteps"] = gState.useSteps;
    serializeJson(response, Serial);
    // When called empty, should send everything back
}; 

void handleRemap(const struct RemapArgs* args) {
    StaticJsonDocument<256> response; 

    if (strcmp(args->axis,"x") == 0) {
        gMapping.x.a = args->a;
        gMapping.x.b = args->b;
    } else if (strcmp(args->axis,"y") == 0){
        gMapping.y.a = args->a;
        gMapping.y.b = args->b;
    } else if (strcmp(args->axis, "z") == 0) {
        gMapping.z.a = args->a;
        gMapping.z.b = args->b;
    }

    response["xa"] = gMapping.x.a;
    response["xb"] = gMapping.x.b;
    response["ya"] = gMapping.y.a;
    response["yb"] = gMapping.y.b;
    response["za"] = gMapping.z.a;
    response["zb"] = gMapping.z.b;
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