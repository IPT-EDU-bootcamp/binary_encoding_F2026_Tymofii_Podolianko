FROM debian:trixie-slim AS compiler
RUN apt-get update && apt-get install -y make clang


FROM compiler AS compile
WORKDIR /build
COPY --link ./ ./
RUN CFLAGS=-static make 


FROM scratch AS output
COPY --link --from=compile /build/rle .
