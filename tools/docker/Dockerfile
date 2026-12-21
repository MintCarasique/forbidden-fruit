# Darwin-on-ARM build environment (XNU armv7): Ubuntu 14.04 + clang-3.4 + darwin-sdk.
# Build context: a directory with a clone of darwin-on-arm/darwin-sdk (see tools/build-toolchain-image.sh).
FROM ubuntu:14.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
      dpkg-dev devscripts debhelper fakeroot clang-3.4 llvm-3.4-dev llvm-dev uuid-dev libssl-dev \
      libblocksruntime-dev libc6-dev-i386 gcc-multilib g++-multilib build-essential flex tcsh bison \
      automake autoconf autogen libtool gobjc libdb-dev u-boot-tools perl python git ca-certificates \
      unifdef xz-utils bzip2 cpio file hfsprogs gcc-arm-none-eabi libnewlib-arm-none-eabi \
      libncurses5-dev zlib1g-dev libbz2-dev libpng-dev wget \
 && rm -rf /var/lib/apt/lists/*
# clang-3.4 in trusty installs /usr/bin/clang itself: no symlinks needed.
SHELL ["/bin/bash", "-o", "pipefail", "-c"]
COPY darwin-sdk /build/darwin-sdk
# cctools ships ltmain.sh from libtool 2.4.6, trusty has 2.4.2: regenerate the autotools files.
RUN cd /build/darwin-sdk/cctools && rm -f ltmain.sh aclocal.m4 m4/libtool.m4 m4/lt*.m4 \
 && libtoolize --force --copy --install && autoreconf -fi > /build/autoreconf.log 2>&1 || (tail -40 /build/autoreconf.log; exit 1)
RUN cd /build/darwin-sdk && make install DESTDIR=/ > /build/darwin-sdk-install.log 2>&1 || (tail -80 /build/darwin-sdk-install.log; exit 1)
# cctools as (prefix=/usr) looks for backends in /usr/libexec/as/<arch>/as
RUN mkdir -p /usr/libexec && ln -s /opt/Developer/Toolchains/DarwinARM.toolchain/usr/libexec/as /usr/libexec/as
ENV DEVELOPER_DIR=/opt/Developer
ENV PATH=/opt/Developer/Toolchains/DarwinARM.toolchain/usr/bin:/opt/Developer/usr/bin:$PATH
WORKDIR /work
