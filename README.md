# Distributed Image Processing System

SIFT feature extraction pipeline using C++17, ZeroMQ, and OpenCV.

## Installation

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libzmq3-dev libopencv-dev libsqlite3-dev pkg-config
```

## Build

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
```

## Run

Start each component in a separate terminal:

```bash
# Terminal 1: Data logger
./build/bin/data_logger image_data.db

# Terminal 2: Feature extractor
./build/bin/feature_extractor

# Terminal 3: Feature extractor (optional, for parallel processing)
./build/bin/feature_extractor

# Terminal 4: Image generator
./build/bin/image_generator ~/path/to/images/

# Terminal 5: View results (after processing)
./build/bin/viewer image_data.db 1
```

Stop any component with Ctrl+C.

## Architecture

![System Architecture](system.svg)

## Query Database

```bash
sqlite3 image_data.db "SELECT COUNT(*) FROM images;"
sqlite3 image_data.db "SELECT image_id, num_keypoints FROM images ORDER BY image_id;"
```
