# IMPORTANT: If compiling for a different router, specify your custom OpenWrt SDK path here.
# Note: Compatibility with other hardware is not guaranteed, as this has only been tested 
# on the ASUS RT-N14U running OpenWrt.
export TOOLCHAIN_BIN=~/openwrt-sdk-23.05.5-ramips-mt7620_gcc-12.3.0_musl.Linux-x86_64/staging_dir/toolchain-mipsel_24kc_gcc-12.3.0_musl/bin
make clean
make CC="$TOOLCHAIN_BIN/mipsel-openwrt-linux-gcc -static" SDL_CFLAGS="" SDL_LIBS="" LIBS="-lm"

# Deployment Configuration:
# - Modify the destination path below to change where the game files will be copied on the target.
# - Ensure your machine is connected to the router (via Ethernet/Wi-Fi) before running the transfer.
# - Update the IP address and/or SSH username if your router uses non-default settings.

# Uncomment the lines below to enable automated deployment of binaries and game assets:

#scp -O fbdoom root@192.168.1.1:/tmp/doom
#scp -O doom1.wad root@192.168.1.1:/tmp/DOOM1.WAD
#scp -O start.sh root@192.168.1.1:/tmp/start.sh