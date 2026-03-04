import serial 
import json
import sys
import time



def main():

    comPort = sys.argv[1]

    try:
        ser = serial.Serial(comPort, 115200, timeout=1)

    except:
        print("Failed in connecting")

    time.sleep(1)

    print(f"Connected to comport {comPort}")

    time.sleep(1)


if __name__ == "__main__":
    main()
