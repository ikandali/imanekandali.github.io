FROM gcc:13 AS builder
WORKDIR /build
COPY CMakeLists.txt .
COPY src/ src/
RUN apt-get update && apt-get install -y cmake && \
    cmake -B out -DCMAKE_BUILD_TYPE=Release && \
    cmake --build out --parallel

FROM debian:bookworm-slim
RUN mkdir -p /data
COPY --from=builder /build/out/bms_edge /usr/local/bin/bms_edge
ENV CAN_INPUT=/data/can_bus.log
ENV MQTT_OUTPUT=/data/mqtt_out.lp
ENV STORE_PATH=/data/edge_store.lp
CMD ["bms_edge"]
