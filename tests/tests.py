import socket
import time

sock1 = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock1.connect(("localhost", 6667))

sock2 = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock2.connect(("localhost", 6667))

sock1.sendall(b"NICK jericho\r\n")
sock2.sendall(b"NICK emmanuel\r\nUSER real_manny 0 * !emmanuel setiabudi\r\n")

time.sleep(2.5)

sock2.sendall(b"PRIVMSG jericho :hi whats up\r\n")
data = sock1.recv(4096)

print(data.decode())

time.sleep(3)

sock1.sendall(b"PING :oijsp\r\n")

time.sleep(3)

data = sock1.recv(4096)

print(data.decode())