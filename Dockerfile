FROM debian:trixie-slim@sha256:d7e12182ce18b85b93007c1dedf31f2d29e01ccf3182cc4017c709b6259bc132
RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc-mipsel-linux-gnu binutils-mipsel-linux-gnu gcc g++ make cmake python3 ca-certificates \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /work/ps1-exe-loader
# Run with the parent directory of ps1-exe-loader and ps1-mmce mounted at /work.
CMD ["sh", "-c", "make && cmake -S . -B build/ps1 -DCMAKE_TOOLCHAIN_FILE=cmake/ps1-toolchain.cmake && cmake --build build/ps1 && cmake -S . -B build/host && cmake --build build/host && ctest --test-dir build/host --output-on-failure"]
