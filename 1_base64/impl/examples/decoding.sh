#!/usr/bin/env bash
set -ex

BASE64='zig build run --'

tail --bytes 29 /dev/random > example.bin

$BASE64 --mode encode --input-file example.bin
xxd example.bin

$BASE64 --mode decode --input-file example.bin.base64 --output-file /dev/stdout | xxd
