import sys
import socket
import time
import errno
import os 

irc_port : int = 6667
argc : int = len(sys.argv)

with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
    sock.setblocking(False)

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
    
    recv_buffer : str = ""
    while True:
        message_sent : str = input() + "\r\n"
        sock.sendall(message_sent.encode("utf-8"))

        message_read : str = ""
        try:
            data = sock.recv(4096)
            message_read = data.decode()
            recv_buffer += message_read
        except BlockingIOError:
            pass 
        except OSError as e:
            print(f"Socket error {e.errno}: {e.strerror}")
            sys.exit(1)

        msg_end_pos : int = 0
        while True:
            msg_end_pos = recv_buffer.find("\r\n")
            if msg_end_pos == -1:
                break

            print(recv_buffer[0 : msg_end_pos])
            recv_buffer = recv_buffer[msg_end_pos + 2:]
    


        
