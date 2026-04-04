DRIVE=/dev/ttyACM0
BAUD=115200
FQBN=arduino:avr:uno

all: upload serial monitor

upload: 
	arduino-cli compile jsonCommand/jsonCommand.ino -b $(FQBN)
	arduino-cli upload jsonCommand/jsonCommand.ino -p $(DRIVE) -b $(FQBN)
	sleep 2

serial:
	python3 pythonClient/main.py $(DRIVE)