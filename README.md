# Internet Relay Chat Server

Note on AI use: No ai agents (cursor, claude code) were used in the creation of this project. AI was used for research, brainstorming, and as a last resort when debugging. AI was also used to create the Dockerfile and CMake configurations

## How to build

### IRC Server

1. Install [Docker desktop](https://www.docker.com/products/docker-desktop/). Make sure WSL2 integration is on if you are using WSL.

2. Navigate to the repository root, open the command terminal, and run the following command to build the docker image:

```bash
    docker build -t irc-dev .
```

3. Run the development container by running the following command:

```bash
docker run -it --rm \
    --name irc-dev \
    -v "$PWD:/app" \
    -w /app \
    -p 6667:6667 \
    irc-dev
```

4. Build the project by running the following commands inside of the container:

```bash
cmake --preset release
cmake --build --preset release
```

5. Run the executable.

```bash
./build/release/irc
```

### IRC Client

1. Install [Python](python.org/downloads/)

2. Run client.py

```bash
python3 client.py <IRC server address>
```

## What is IRC?

## Architecture

![IRC Architecture Diagram](IRC-Architecture.png)