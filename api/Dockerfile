FROM debian:bookworm-slim AS builder
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates cmake g++ make && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt ./
COPY include/ include/
COPY src/ src/
COPY apps/ apps/
COPY api/ api/
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DRISKFORGE_BUILD_API=ON -DQRE_BUILD_TESTS=OFF && \
    cmake --build build --target riskforge_api --parallel 2

FROM debian:bookworm-slim
WORKDIR /app
COPY --from=builder /src/build/api/riskforge_api ./
COPY data/sample_prices.csv ./data/sample_prices.csv
USER 65534:65534
EXPOSE 8080
ENTRYPOINT ["./riskforge_api", "--container"]
