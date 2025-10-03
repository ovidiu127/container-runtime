sudo apt-get update
sudo apt-get install -y busybox-static iproute2 util-linux

sudo mkdir -p ./dockfs/{bin,proc,dev,sys,run,tmp}
sudo chmod 1777 ./dockfs/tmp

sudo install -m 755 /bin/busybox ./dockfs/bin/busybox
sudo ln -sf busybox ./dockfs/bin/sh

sudo mknod -m 666 ./dockfs/dev/null c 1 3 || true
sudo mknod -m 666 ./dockfs/dev/zero c 1 5 || true