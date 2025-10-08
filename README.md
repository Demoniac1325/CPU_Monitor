# CPU Monitor Test 

## build

### client
```bash
cd c_client
make
./udp_client           # total + per_core
# или
./udp_client --total-only
```

### server
```bash
cd qt_server
sudo apt install -y qt6-base-dev qt6-charts-dev || sudo apt install -y qtbase5-dev libqt5charts5-dev
mkdir build && cd build
cmake ..
make -j
./QtUdpCpuServerPro --window=300 --port=1234
```

