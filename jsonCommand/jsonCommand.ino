#include <Arduino.h>
#include <ArduinoJson.h>
#include <math.h>

#define X_LIMIT_POS 2
#define X_LIMIT_NEG 13
#define Y_LIMIT_NEG 12
#define Y_LIMIT_POS 5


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

struct PosCmdArgs {
    float x;
    float y;
    float z;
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
    int stepsPerRevolution = 1600;
    int useSteps = 0;
    int minDelay = 1600;   // starting speed (slow) in microseconds
    int maxDelay = 800;   // top speed (fast) in microseconds  
    int accelSteps = 200; // steps to ramp up/down over
    int delay = 800;      // kept for homing and legacy use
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

struct Position {
    long x = 0;
    long y = 0;
    long z = 0;
};

struct Position gPos;

#define HOME_BACKOFF 250  // steps to back off after switch triggers
#define HOME_SPEED   800  // microseconds delay during homing (slower = more torque)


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
        command->args.posCmd.x = doc["x"] | 0.0f;
        command->args.posCmd.y = doc["y"] | 0.0f;
        command->args.posCmd.z = doc["z"] | 0.0f;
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

float sCurveDelay(int i, int accel, int minDelay, int maxDelay) {
    // Sinusoidal ease — maps linear progress to smooth curve
    float t = (float)i / accel;                          // 0.0 to 1.0
    float smoothT = 0.5f * (1.0f - cos(t * PI));        // 0.0 to 1.0 smoothly
    return minDelay - ((minDelay - maxDelay) * smoothT); // interpolate delays
}

void stepWithAccel(int stepPin, int dirPin, int steps) {
    if (steps == 0) return;

    digitalWrite(dirPin, steps > 0 ? HIGH : LOW);
    delayMicroseconds(50);

    int absSteps = abs(steps);
    int accel = min(gState.accelSteps, absSteps / 2); // don't accel more than half the move

    for (int i = 0; i < absSteps; i++) {
        int currentDelay;

        
        if (i < accel) {
            currentDelay = (int)sCurveDelay(i, accel, gState.minDelay, gState.maxDelay);
        } else if (i >= absSteps - accel) {
            int stepsFromEnd = absSteps - i;
            currentDelay = (int)sCurveDelay(stepsFromEnd, accel, gState.minDelay, gState.maxDelay);
        } else {
            currentDelay = gState.maxDelay;
        }

        digitalWrite(stepPin, HIGH);
        delayMicroseconds(currentDelay);
        digitalWrite(stepPin, LOW);
        delayMicroseconds(currentDelay);
    }
}

void handleMove(const struct PosCmdArgs *args) {
    float revolutionFactor = (gState.useSteps ? 1.0f : (float)gState.stepsPerRevolution);
    long xSteps = lround(args->x * revolutionFactor);
    long ySteps = lround(args->y * revolutionFactor);
    long zSteps = lround(args->z * revolutionFactor);

    int xAbsSteps = abs(xSteps);
    int yAbsSteps = abs(ySteps);
    int zAbsSteps = abs(zSteps);
    int maxSteps = max(xAbsSteps, max(yAbsSteps, zAbsSteps));
    int accel = min(gState.accelSteps, maxSteps / 2);

    digitalWrite(gMapping.x.dir, xSteps > 0 ? LOW : HIGH);
    digitalWrite(gMapping.y.dir, ySteps > 0 ? LOW : HIGH);
    digitalWrite(gMapping.z.dir, zSteps > 0 ? LOW : HIGH);
    delayMicroseconds(50);

    int xRem = xAbsSteps;
    int yRem = yAbsSteps;
    int zRem = zAbsSteps;

    for (int i = 0; i < maxSteps; i++) {
        if (digitalRead(X_LIMIT_NEG) == LOW || digitalRead(X_LIMIT_POS) == LOW) xRem = 0;
        if (digitalRead(Y_LIMIT_NEG) == LOW || digitalRead(Y_LIMIT_POS) == LOW) yRem = 0;

        int currentDelay;
        if (i < accel) {
            currentDelay = (int)sCurveDelay(i, accel, gState.minDelay, gState.maxDelay);
        } else if (i >= maxSteps - accel) {
            int stepsFromEnd = maxSteps - i;
            currentDelay = (int)sCurveDelay(stepsFromEnd, accel, gState.minDelay, gState.maxDelay);
        } else {
            currentDelay = gState.maxDelay;
        }

        if (xRem > 0) { digitalWrite(gMapping.x.step, HIGH); }
        if (yRem > 0) { digitalWrite(gMapping.y.step, HIGH); }
        if (zRem > 0) { digitalWrite(gMapping.z.step, HIGH); }

        delayMicroseconds(currentDelay);

        if (xRem > 0) { digitalWrite(gMapping.x.step, LOW); xRem--; }
        if (yRem > 0) { digitalWrite(gMapping.y.step, LOW); yRem--; }
        if (zRem > 0) { digitalWrite(gMapping.z.step, LOW); zRem--; }

        delayMicroseconds(currentDelay);
    }

    gPos.x += xSteps;
    gPos.y += ySteps;
    gPos.z += zSteps;

    StaticJsonDocument<256> json;
    json["name"] = "Moving";
    json["x"] = gPos.x;
    json["y"] = gPos.y;
    json["z"] = gPos.z;
    serializeJson(json, Serial);
}



void handleStart() {};
void handleStop() {};
void homeAxis(int stepPin, int dirPin, int limitPin, long &posTracker) {
    digitalWrite(dirPin, HIGH);
    delayMicroseconds(50);

    while (digitalRead(limitPin) == HIGH) {
        digitalWrite(stepPin, HIGH);
        delayMicroseconds(gState.delay);  // was HOME_SPEED
        digitalWrite(stepPin, LOW);
        delayMicroseconds(gState.delay);  // was HOME_SPEED
    }

    digitalWrite(dirPin, LOW);
    delayMicroseconds(50);
    for (int i = 0; i < HOME_BACKOFF; i++) {
        digitalWrite(stepPin, HIGH);
        delayMicroseconds(gState.delay);  // was HOME_SPEED
        digitalWrite(stepPin, LOW);
        delayMicroseconds(gState.delay);  // was HOME_SPEED
    }

    posTracker = 0;
}

void handleHome(const struct HomeArgs *args) {
    StaticJsonDocument<128> response;

    switch (args->axis) {
        case AXIS_X:
            homeAxis(gMapping.x.step, gMapping.x.dir, X_LIMIT_NEG, gPos.x);
            response["homed"] = "x";
            break;
        case AXIS_Y:
            homeAxis(gMapping.y.step, gMapping.y.dir, Y_LIMIT_NEG, gPos.y);
            response["homed"] = "y";
            break;
        case AXIS_ALL:
            // Y first, then X (safer for pick and place)
            homeAxis(gMapping.y.step, gMapping.y.dir, Y_LIMIT_NEG, gPos.y);
            homeAxis(gMapping.x.step, gMapping.x.dir, X_LIMIT_NEG, gPos.x);
            response["homed"] = "all";
            break;
        default:
            response["err"] = "unknown_axis";
            break;
    }

    response["x"] = gPos.x;
    response["y"] = gPos.y;
    response["z"] = gPos.z;
    serializeJson(response, Serial);
}
void handleStatus() {
    StaticJsonDocument<128> response;
    response["x"] = gPos.x;
    response["y"] = gPos.y;
    response["z"] = gPos.z;
    response["delay"] = gState.delay;
    response["stepsPerRevolution"] = gState.stepsPerRevolution;
    response["useSteps"] = gState.useSteps;
    response["minDelay"] = gState.minDelay;
    response["maxDelay"] = gState.maxDelay;
    response["accelSteps"] = gState.accelSteps;
    serializeJson(response, Serial);
}
void handleChange(const struct ChangeArgs *args) {
    // Should change and send back the value 
    StaticJsonDocument<512> response;
    // Serial.print("DEBUG handleChange setting: ");
    // Serial.println(args->setting);
    // Serial.print("DEBUG handleChange value: ");
    // Serial.println(args->value);

    //TODO: LMAO change is not working right now

    if (strcmp(args->setting, "minDelay") == 0) {
        gState.minDelay = atoi(args->value);
    } else if (strcmp(args->setting, "maxDelay") == 0) {
        gState.maxDelay = atoi(args->value);
    } else if (strcmp(args->setting, "accelSteps") == 0) {
        gState.accelSteps = atoi(args->value);
    }


    response["stepsPerRevolution"] = gState.stepsPerRevolution;
    response["useSteps"] = gState.useSteps;
    response["delay"] = gState.delay;
    response["minDelay"] = gState.minDelay;       // add
    response["maxDelay"] = gState.maxDelay;       // add
    response["accelSteps"] = gState.accelSteps;   // add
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
    pinMode(X_LIMIT_POS, INPUT_PULLUP); 
    pinMode(X_LIMIT_NEG, INPUT_PULLUP);   // limit switch
    pinMode(Y_LIMIT_NEG, INPUT_PULLUP);   // limit switch
    pinMode(Y_LIMIT_POS, INPUT_PULLUP);   // limit switch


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