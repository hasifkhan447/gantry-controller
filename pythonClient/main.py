import serial 
import json
import sys
import time



def main():

    comPort = sys.argv[1]

    try:
        ser = serial.Serial(comPort, 115200, timeout=1)
        time.sleep(1)
        print(f"Connected to comport {comPort}")
    except:
        print("Failed in connecting")




    print("Hello from pythonclient!")


if __name__ == "__main__":
    main()
