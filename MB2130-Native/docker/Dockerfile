# Native CUPS server for the Panasonic KX-MB2100 series: linux/arm64, linux/arm/v7, linux/amd64.
# Build from the repository root:  docker build -f MB2130-Native/docker/Dockerfile -t mb2130-native .
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc make libc6-dev libcups2-dev libcupsimage2-dev python3-minimal
COPY MB2130-Native /src
COPY MB2130-Docker/mccgdi-2.0.10-x86_64/data/L_LGJDCT.TBL /table.tbl
RUN cd /src && make clean && make install DESTDIR=/out TABLE=/table.tbl

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends cups cups-client cups-filters ghostscript && rm -rf /var/lib/apt/lists/*
COPY --from=build /out/ /
COPY MB2130-Native/docker/entrypoint.sh /
EXPOSE 631
CMD ["/entrypoint.sh"]
