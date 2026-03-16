import serial 
import json
import sys
import re
import time
import cmd
import threading
import sys
import math
from colorama import init, Fore, Style
init(autoreset=True)  # Colorama autoreset

class GantryREPL(cmd.Cmd):
    prompt = f"{Fore.LIGHTYELLOW_EX}gantry> {Style.RESET_ALL}"
    intro = f"""{Fore.LIGHTCYAN_EX}
    
    ██████╗  █████╗ ███╗   ██╗████████╗██████╗ ██╗   ██╗
   ██╔════╝ ██╔══██╗████╗  ██║╚══██╔══╝██╔══██╗╚██╗ ██╔╝
   ██║  ███╗███████║██╔██╗ ██║   ██║   ██████╔╝ ╚████╔╝ 
   ██║   ██║██╔══██║██║╚██╗██║   ██║   ██╔══██╗  ╚██╔╝  
   ╚██████╔╝██║  ██║██║ ╚████║   ██║   ██║  ██║   ██║   
    ╚═════╝ ╚═╝  ╚═╝╚═╝  ╚═══╝   ╚═╝   ╚═╝  ╚═╝   ╚═╝  

        ██████╗ ██████╗  ██████╗      ██╗███████╗ ██████╗████████╗
        ██╔══██╗██╔══██╗██╔═══██╗     ██║██╔════╝██╔════╝╚══██╔══╝
        ██████╔╝██████╔╝██║   ██║     ██║█████╗  ██║        ██║   
        ██╔═══╝ ██╔══██╗██║   ██║██   ██║██╔══╝  ██║        ██║   
        ██║     ██║  ██║╚██████╔╝╚█████╔╝███████╗╚██████╗   ██║   
        ╚═╝     ╚═╝  ╚═╝ ╚═════╝  ╚════╝ ╚══════╝ ╚═════╝   ╚═╝
    
    Gantry controller :) - Made by HAK{Style.RESET_ALL}"""

    def __init__(self, port):
        super().__init__()
        self.ser = serial.Serial(port, 115200, timeout=1)
        self._response_received = threading.Event()
        time.sleep(1)
        self._reader = threading.Thread(target=self._read_loop, daemon=True)
        self._reader.start()
    
    def _send(self, payload: dict):
        msg = (json.dumps(payload) + '\n').encode()
        print(f">> \n{Fore.LIGHTCYAN_EX}{json.dumps(payload, indent=2)}{Style.RESET_ALL}")
        self.ser.write(msg)
    
    # --- These are the commands we need for the layer --- 

    def do_move(self, args: str):
        """move x <d> | move y <d> | move z <d> | move xy <d1> <d2> | move xyz <d1> <d2> <d3>"""
        parts = args.split()
        movCmdWithArgs = {"cmd": "move", "x": 0, "y": 0, "z": 0}

        try:
            axes = parts[0]
            values = parts[1:]
            if not re.match(r"^[xyz]+$", axes):
                raise ValueError(f"Unknown axis {axes}")
            for (axis, val) in zip(axes, values):
                try:
                    movCmdWithArgs[axis] = float(val)  # was int()
                except ValueError:
                    raise ValueError(f"Expected a number for axis {axis}, got {val}")
            self._send(movCmdWithArgs)
        except Exception as e:
            print(e)
    
    def do_home(self, args: str):
        """home | home x | home y — homes all axes or a specific one"""
        parts = args.strip().split()
        axis = parts[0] if parts else "all"

        if axis not in ("x", "y", "all"):
            print(f"Unknown axis '{axis}'. Use: home | home x | home y")
            return

        self._send({"cmd": "home", "axis": axis})

    def do_status(self, _):
        """status — prints current position and settings"""
        self._send({"cmd": "status"})
        
    
    def do_change(self, args : str): # Need to define what arguments we will be changing

        """
        This can be used to change three base variables:
        stepsPerRevolution
        Delay/Speed
        useRev (whether to interpret everything as revolutions or steps)

        change steps 12
        change rev 1 (changes to revolutions)
        change rev 0 (changes to steps)
        change (simply prints out the state)
        """


        #TODO: Proper error detection here

        changeWithArgs = {
            "cmd" : "change",
            "setting" : "",
            "value" : 0
        }
        parts = args.split(maxsplit=1)
        command = parts[0] if parts else None
        value = parts[1] if len(parts) > 1 else None
        if command == "steps":
            value = parts[1]
            changeWithArgs["setting"] = "stepsPerRevolution";
            changeWithArgs["value"] = int(value)

        elif command == "rev":
            changeWithArgs["setting"] = "useSteps"
            changeWithArgs["value"] = value
            
        elif command == "delay":
            value = parts[1]
            changeWithArgs["setting"] = "delay"
            changeWithArgs["value"] = str(value); # If I use int I get weird errors, ideally I should use int

        elif command == "speed":
            print("Working on this rn")
        elif command == "minDelay":
            changeWithArgs["setting"] = "minDelay"
            changeWithArgs["value"] = str(parts[1])
        elif command == "maxDelay":
            changeWithArgs["setting"] = "maxDelay"
            changeWithArgs["value"] = str(parts[1])
        elif command == "accelSteps":
            changeWithArgs["setting"] = "accelSteps"
            changeWithArgs["value"] = str(parts[1])
            
        self._send(changeWithArgs)
                       

    def do_remap(self, args : str):
        parts = args.split()
        axis = parts[0]
        step = parts[1]
        dir = parts[2]
        remapWithArgs = {
            "cmd" : "remap",
            "axis" : axis,
            "step" : step,
            "dir" : dir
        }
        self._send(remapWithArgs)


    def do_exit(self, _):
        self.ser.close()
        return True


    do_EOF = do_exit

    def _send_and_wait(self, payload: dict, timeout: float = 10.0):
        self._send(payload)
        time.sleep(timeout)

    def _read_loop(self):
        while True:
            try:
                line = self.ser.readline().decode('utf-8', errors='replace').strip()
                if not line:
                    continue
                try:
                    parsed = json.loads(line)
                    pretty = json.dumps(parsed, indent=2)
                    print(f"\n{Fore.GREEN}<< {pretty} {Style.RESET_ALL}\n{self.prompt}", end="", flush=True)
                except json.JSONDecodeError:
                    print(f"\n{Fore.GREEN}<< {line}{Style.RESET_ALL}\n{self.prompt}", end="", flush=True)
                
                # Signal that a response was received
                if hasattr(self, '_response_received'):
                    self._response_received.set()

            except Exception as e:
                print(f"{Fore.RED}Reader error {e}{Style.RESET_ALL}")

    def do_demo(self, _):
        """demo — runs a helix to demonstrate coordinated XYZ movement"""
        steps = 32
        radius = 0.8
        z_amplitude = 0.8
        loops = 2

        print(f"{Fore.LIGHTYELLOW_EX}Homing before demo...{Style.RESET_ALL}")
        self._send_and_wait({"cmd": "home", "axis": "all"}, timeout=15.0)

        # Lift Z to start position
        print(f"{Fore.LIGHTYELLOW_EX}Moving to start position...{Style.RESET_ALL}")
        self._send_and_wait({"cmd": "move", "x": 0.0, "y": 0.0, "z": 1.0}, timeout=5.0)

        print(f"{Fore.LIGHTYELLOW_EX}Running helix demo...{Style.RESET_ALL}")

        prev_x, prev_y, prev_z = 0.0, 0.0, 1.0

        for i in range(steps * loops + 1):
            t = (i / steps) * 2 * math.pi

            curr_x = radius - radius * math.cos(t)
            curr_y = radius - radius * math.sin(t)
            curr_z = 1.0 + z_amplitude * math.sin(t)

            dx = round(curr_x - prev_x, 4)
            dy = round(curr_y - prev_y, 4)
            dz = round(curr_z - prev_z, 4)

            if abs(dx) > 0.001 or abs(dy) > 0.001 or abs(dz) > 0.001:
                self._send_and_wait({"cmd": "move", "x": dx, "y": dy, "z": dz}, timeout=0.3)

            prev_x, prev_y, prev_z = curr_x, curr_y, curr_z

        print(f"{Fore.LIGHTYELLOW_EX}Returning home...{Style.RESET_ALL}")
        self._send_and_wait({"cmd": "home", "axis": "all"}, timeout=15.0)


def main(): 
    port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
    try:
        GantryREPL(port).cmdloop()
    except Exception as e: 
        print(f"Failed to connect : {e}")


if __name__ == "__main__":
    main()
