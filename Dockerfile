# A Linux/amd64 host toolchain that produces Motorola 68k Palm OS binaries.
# Build with: make image
ARG BASE_IMAGE=ubuntu:24.04

FROM ${BASE_IMAGE} AS tools
ARG PRC_TOOLS_REF=v2.3.6
ARG PILRC_REF=master
ARG SDK_REF=master
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates git build-essential autoconf automake \
    libncurses-dev flex bison texinfo gperf patch && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /src
# Resolve the refs and retain exact commit IDs so the image can be traced back
# to the sources used to build it.
RUN set -eux; \
    git init prc-tools; \
    git -C prc-tools fetch --depth 1 https://github.com/jichu4n/prc-tools-remix.git "${PRC_TOOLS_REF}"; \
    git -C prc-tools checkout --detach FETCH_HEAD; \
    cd prc-tools; \
    bash tools/build.sh
RUN set -eux; \
    git init pilrc; \
    git -C pilrc fetch --depth 1 https://github.com/jichu4n/pilrc.git "${PILRC_REF}"; \
    git -C pilrc checkout --detach FETCH_HEAD; \
    cd pilrc; \
    (cd unix && aclocal && automake --add-missing && autoconf); \
    CFLAGS="-std=gnu89 -O2 -fcommon -w" ./unix/configure --prefix=/usr; \
    make -j2; \
    make DESTDIR=/src/pilrc-dist install
RUN set -eux; \
    git init palm-sdk; \
    git -C palm-sdk fetch --depth 1 https://github.com/jichu4n/palm-os-sdk.git "${SDK_REF}"; \
    git -C palm-sdk checkout --detach FETCH_HEAD; \
    test -f palm-sdk/sdk-4/include/PalmOS.h; \
    printf 'prc-tools %s\npilrc %s\npalm-os-sdk %s\n' \
        "$(git -C prc-tools rev-parse HEAD)" \
        "$(git -C pilrc rev-parse HEAD)" \
        "$(git -C palm-sdk rev-parse HEAD)" > /src/toolchain-versions.txt

FROM ${BASE_IMAGE} AS buildkit
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    make python3 file libncurses6 libtinfo6 libstdc++6 zlib1g && \
    rm -rf /var/lib/apt/lists/*
COPY --from=tools /src/prc-tools/dist/usr/ /usr/
COPY --from=tools /src/pilrc-dist/usr/ /usr/
COPY --from=tools /src/palm-sdk/sdk-4/ /opt/palmdev/sdk-4/
COPY --from=tools /src/toolchain-versions.txt /opt/palmdev/toolchain-versions.txt
RUN palmdev-prep -d sdk-4 && \
    m68k-palmos-gcc --version && \
    command -v m68k-palmos-g++ && \
    command -v m68k-palmos-gdb && \
    command -v build-prc && \
    command -v pilrc

WORKDIR /work
CMD ["make", "-f", "mk/palm-app.mk", "check"]
