
#! /bin/bash

if [ -d "wolfBoot" ]; then
    if [ ! -f "image1_v1_signed.bin" ]; then
        ./wolfBoot/tools/keytools/sign --ed25519 --sha256 image1.bin wolfBoot/wolfboot_signing_private_key.der 1
    fi

    if [ ! -f "image2_v2_signed.bin" ]; then
        ./wolfBoot/tools/keytools/sign --ed25519 --sha256 image2.bin wolfBoot/wolfboot_signing_private_key.der 2
    fi
fi
