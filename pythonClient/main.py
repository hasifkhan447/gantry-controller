import serial 
import json
import sys
import re
import time
import cmd
import threading
import sys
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
        time.sleep(1)

        self._reader = threading.Thread(target=self._read_loop, daemon=True)
        self._reader.start()

    def _read_loop(self):
        while True:
            try: 
                line = self.ser.readline().decode('utf-8', errors='replace').strip()
                if not line:
                    continue
                try:
                    parsed = json.loads(line)
                    pretty = json.dumps(parsed, indent=2)
                    print(f"\n{Fore.GREEN}<< {pretty} {Style.RESET_ALL}\n{self.prompt}", end="",flush=True)
                except json.JSONDecodeError:
                    # Not JSON, just print it raw
                    print(f"\n{Fore.GREEN}<< {line}{Style.RESET_ALL}\n{self.prompt}", end="", flush=True)
            except Exception as e:
                print(f"{Fore.RED}Reader error {e}{Style.RESET_ALL}")

    def _send(self, payload : dict):
        msg = (json.dumps(payload) + '\n').encode()
        print(f">> \n{Fore.LIGHTCYAN_EX}{json.dumps(payload, indent=2)}{Style.RESET_ALL}")
        self.ser.write(msg)

    # --- These are the commands we need for the layer --- 

    def do_move(self, args : str):
        """move x <d> | move y <d> | move z <d> | move xy <d1> <d2> | move xyz <d1> <d2> <d3>"""
        parts = args.split()

        movCmdWithArgs = {
            "cmd" : "move",
            "x" : 0,
            "y" : 0,
            "z" : 0,
        }

        try:
            axes = parts[0] 
            values = parts[1:]
            if not re.match(r"^[xyz]+$",axes): 
                raise ValueError(f"Unknown axis {axes}, use x y z or a combination please")
            for (axis, val) in zip(axes, values):
                try:
                    movCmdWithArgs[axis] = int(val)
                except ValueError:
                    raise ValueError(f"Expected an integer step for axis {axis}, got {val}")


            self._send(movCmdWithArgs)

        except Exception as e:
            print(e)
    
    def do_change(self, args : str): # Need to define what arguments we will be changing

        """
        This can be used to change three base variables:
        stepsPerRevolution
        Delay/Speed
        useRev (whether to interpret everything as revolutions or steps)

        change steps 12
        change rev (changes to revolutions)
        change steps (changes to steps)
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

        elif command == "rev" or command == "step":
            changeWithArgs["setting"] = "useRev"
            changeWithArgs["value"] = 1 if command == "rev" else 0

        elif command == "delay":
            value = parts[1]
            changeWithArgs["setting"] = "delay"
            changeWithArgs["value"] = str(value); # If I use int I get weird errors, ideally I should use int

        elif command == "speed":
            print("Working on this rn")
            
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


def main(): 
    port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
    try:
        GantryREPL(port).cmdloop()
    except Exception as e: 
        print(f"Failed to connect : {e}")


if __name__ == "__main__":
    main()
