import sys
import socket
import time
import errno
import os 
import threading

from prompt_toolkit import PromptSession
from prompt_toolkit.patch_stdout import patch_stdout

def recv_loop(sock : socket.socket):
    buffer : str = ""
    while True:
        try:
            data = sock.recv(4096)

            if not data:
                print("Disconnected from server!")
                sys.exit(1)

            buffer += data.decode("utf-8", errors="replace")

            while "\r\n" in buffer:
                line, buffer = buffer.split("\r\n", 1)

                print(line)

        except OSError as e:
            print(f"Socket error {e.errno}: {e.strerror}")
            sys.exit(1)

irc_port : int = 6667
argc : int = len(sys.argv)

with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
    #sock.setblocking(False)

    address : str = ""

    if argc < 2:
        address = input("Enter IRC server address: ")
    else:
        address = sys.argv[1]
    
    try:
        sock.connect_ex((address, irc_port))
    except OSError as e:
        print(f"Socket error {e.errno}: {e.strerror}")
        sys.exit(1)

    session = PromptSession()

    with patch_stdout():
        rx_thread = threading.Thread(target=recv_loop, args=(sock,), daemon=True)
        rx_thread.start()

        try:
            while True:
                user_input : str = session.prompt("> ") + "\r\n"
                
                sock.sendall(user_input.encode("utf-8"))
        except OSError as e:
            print(f"Socket error {e.errno}: {e.strerror}")
            sys.exit(1)
    


        
