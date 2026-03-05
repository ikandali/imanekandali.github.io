FROM gcc:13 AS builder
WORKDIR /build
COPY CMakeLists.txt .
COPY src/ src/
RUN apt-get update && apt-get install -y cmake && \
    cmake -B out -DCMAKE_BUILD_TYPE=Release && \
    cmake --build out --parallel

FROM debian:bookworm-slim
RUN mkdir -p /data
COPY --from=builder /build/out/bms_end /usr/local/bin/bms_end
ENV CAN_OUTPUT=/data/can_bus.log
ENV LOG_OUTPUT=/data/logbook.log
CMD ["bms_end"]
