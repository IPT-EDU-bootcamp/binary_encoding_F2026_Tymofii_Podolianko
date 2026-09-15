FROM debian:trixie-slim AS zig-compiler

ARG ZIG_VERSION=0.16.0

RUN apt-get update && apt-get install -y curl xz-utils
RUN curl -O https://ziglang.org/download/0.16.0/zig-$(arch)-linux-$ZIG_VERSION.tar.xz
RUN tar -xf zig-$(arch)-linux-$ZIG_VERSION.tar.xz --transform=s/zig-$(arch)-linux-$ZIG_VERSION/zig/ -C /opt
ENV PATH=$PATH:/opt/zig


FROM zig-compiler AS compile
WORKDIR /build
COPY --link --parents src/ build.zig build.zig.zon ./
RUN zig build --release=safe --prefix zig-out install


FROM scratch AS output
COPY --link --from=compile /build/zig-out .
