enum cmdType {
    move,
    home,
    stop,
    start,
    status
};


union moveCmd {
    int Name;
    enum cmdType Name;
    int x; 
    int y; 
    int z;
    int step;
};



void setup() {
}

void loop() {
}