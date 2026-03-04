#include <Arduino.h>
#include <ArduinoJson.h>

enum CmdType
{
    CMD_MOVE,
    CMD_HOME,
    CMD_STOP,
    CMD_START,
    CMD_STATUS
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
    int step;
};

struct MsgArgs
{ // Type signature for any cmd that acts as a message
};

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
        command->args.posCmd.step = doc["step"] | 0;
    }
    else if (strcmp(cmd, "home") == 0)
    {
        command->tag = CMD_HOME;
        const char *axis = doc["axis"] | "all";
        if (strcmp(axis, "x"))
            command->args.homeArg.axis = AXIS_X;
        else if (strcmp(axis, "y"))
            command->args.homeArg.axis = AXIS_Y;
        else if (strcmp(axis, "z"))
            command->args.homeArg.axis = AXIS_Z;
        else if (strcmp(axis, "all"))
            command->args.homeArg.axis = AXIS_ALL;
    }
    else if (strcmp(cmd, "stop") == 0) { command->tag = CMD_STOP; }
    else if (strcmp(cmd, "start") == 0) { command->tag = CMD_START; }
    else if (strcmp(cmd, "status") == 0) { command->tag = CMD_STATUS; }
    else { return false; }

    return true;
};

// TODO Implement basic functions to "perform" actions, i.e. stepping forward

void handleMove(const struct PosCmdArgs *args) {};
void handleHome(const struct HomeArgs *args) {};
void handleStart() {};
void handleStop() {};
void handleStatus() {Serial.print("\{ok?\}");}; // TODO Implement the status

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

        Serial.println(line.c_str());

        if (parseCommand(line.c_str(), &command))
        {
            dispatchCommand(&command);
            Serial.println("{\"ok\" : \"true\"}");
        }
        else
        {
            Serial.println("{\"ok\" : \"false\", \"err\" : \"parse_error\"}");
        };
    };
};