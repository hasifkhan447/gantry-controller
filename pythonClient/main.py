import serial 
import json
import sys
import time


data = {
    "cmd" : "move",
    "x" : 1,
    "y" : 1,
    "z" : 1,
    "step" : 10
}

def main():

    comPort = sys.argv[1]
    try:
        ser = serial.Serial(comPort, 115200, timeout=1)
        time.sleep(1)
        print(f"Connected to comport {comPort}")
        while True:
                json_str = (json.dumps(data) + '\n').encode()
                print("Computer sending:",json_str)
                ser.write(json_str)
                time.sleep(1)
                print("Computer Recieving:", ser.readline().decode().strip())

    except Exception as e:
        print(f"Failed in connecting {e}")





if __name__ == "__main__":
    main()
