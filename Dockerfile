FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential cmake ninja-build qt6-base-dev qt6-qpa-plugins fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /workspace
COPY CMakeLists.txt ./
COPY src ./src
COPY tests ./tests
RUN cmake -S . -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build /build --parallel 2 \
    && ctest --test-dir /build --output-on-failure --verbose

FROM debian:bookworm-slim AS runtime
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      ca-certificates fonts-dejavu-core fonts-noto-core fonts-noto-cjk libqt6widgets6 qt6-qpa-plugins \
      xvfb xauth x11vnc novnc websockify openbox tini tzdata util-linux \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --create-home --uid 10001 lexibox \
    && install -d -o lexibox -g lexibox /data
COPY --from=build /build/lexibox /usr/local/bin/lexibox
COPY docker/desktop.sh /usr/local/bin/desktop.sh
USER lexibox
ENV XDG_DATA_HOME=/data
EXPOSE 6080
ENTRYPOINT ["/usr/bin/tini", "-g", "--", "/bin/sh", "/usr/local/bin/desktop.sh"]
