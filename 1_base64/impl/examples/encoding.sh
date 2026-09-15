#!/usr/bin/env bash
set -ex

BASE64='zig build run --'

tail --bytes 27 /dev/random > example.bin
$BASE64 --mode encode --input-file example.bin
cat example.bin.base64
tail --bytes 28 /dev/random > example.bin
$BASE64 --mode encode --input-file example.bin
cat example.bin.base64
tail --bytes 29 /dev/random > example.bin
$BASE64 --mode encode --input-file example.bin
cat example.bin.base64

tail --bytes 112 /dev/random > example.bin
$BASE64 --mode encode --input-file example.bin
cat example.bin.base64
tail --bytes 113 /dev/random > example.bin
$BASE64 --mode encode --input-file example.bin
cat example.bin.base64
tail --bytes 114 /dev/random > example.bin
$BASE64 --mode encode --input-file example.bin
cat example.bin.base64
tail --bytes 115 /dev/random > example.bin
$BASE64 --mode encode --input-file example.bin
cat example.bin.base64
