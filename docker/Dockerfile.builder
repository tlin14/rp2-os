FROM --platform=linux/arm/v7 alpine:3.21

RUN apk add --no-cache \
    build-base \
    cmake \
    ninja \
    git \
    linux-headers \
    musl-dev \
    busybox-static \
    cpio \
    gzip \
    e2fsprogs \
    python3

WORKDIR /work
