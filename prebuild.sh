#! /bin/bash

if [ ! -d "wolfBoot" ]; then
    git clone https://github.com/wolfSSL/wolfBoot.git
    cd wolfBoot
    git submodule update --init
    make distclean
    cp ../wolfBootLibrary.config .config
    make CROSS_COMPILE=/opt/microchip/xc32/v5.00/bin/bin/pic32c- CFLAGS_EXTRA="-mfloat-abi=hard" V=1
fi
