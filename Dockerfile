FROM gcc:13 AS builder
RUN apt-get update && apt-get install -y --no-install-recommends cmake && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY CMakeLists.txt ./
COPY src ./src
COPY third_party ./third_party
RUN cmake -S . -B build -DBATTLESNAKE_NATIVE=OFF && cmake --build build --target battlesnake -j"$(nproc)"

FROM debian:bookworm-slim
WORKDIR /app
COPY --from=builder /app/build/battlesnake /app/battlesnake
ENV PORT=8080
EXPOSE 8080
CMD ["/app/battlesnake"]
