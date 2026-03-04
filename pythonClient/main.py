import serial 
import json
import sys
import time


data = {
    "cmd" : "status"
}

def main():

    comPort = sys.argv[1]
    try:
        ser = serial.Serial(comPort, 115200, timeout=1)
        time.sleep(1)
        print(f"Connected to comport {comPort}")
    except Exception as e:
        print(f"Failed in connecting {e}")

    while True:
            json_str = json.dumps(data, indent=4).encode()
            ser.write(json_str)
            time.sleep(1)




if __name__ == "__main__":
    main()
