
FROM ubuntu:24.04

# Install development tools
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    gdb \
    git \
    clangd \
    iproute2 \
    netcat-openbsd \
    && rm -rf /var/lib/apt/lists/*

# Project working directory
WORKDIR /app

# Document the port used by the IRC server
EXPOSE 6667

# Start an interactive shell by default
CMD ["/bin/bash"]
