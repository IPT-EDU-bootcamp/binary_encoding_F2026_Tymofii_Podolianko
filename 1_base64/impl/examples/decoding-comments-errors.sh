#!/usr/bin/env bash
set -e

BASE64='./zig-out/bin/base64'

echo -e "0rf76Gi7ugoL1nxC47kWILfRhWTLh\\JgCa1aDt5Bm3mnWHC5spx1ubh2YkPf7IqKnHLMw0+FCmQn\n-comment\nAAAA" > example.bin.base64
echo "Commented file:"
cat example.bin.base64
$BASE64 --mode decode --input-file example.bin.base64 --output-file /dev/stdout | xxd

echo "0rf76Gi7ugoL1nxC47kWILfRhWTLh\JgCa1aDt5Bm3mnWHC5spx1ubh2YkPf7IqKnHLMw0+FCmQnAAAA" > example.bin.base64
echo "Incorrect line length:"
cat example.bin.base64
$BASE64 --mode decode --input-file example.bin.base64 --output-file /dev/stdout | xxd

echo "0rf76Gi7ugoL1nxC47kWILfRhWTLh\JgCa1aDt5Bm3mnWHC5spx1ubh2YkPf7IqKnHLMw0+FAA" > example.bin.base64
echo "Incorrect line length:"
cat example.bin.base64
$BASE64 --mode decode --input-file example.bin.base64 --output-file /dev/stdout | xxd

echo "0rf76Gi7ugoL1nxC47kWILfRhWTLh\JgCa1aDt5Bm3mnWHC5spx1ubh2YkPf7IqKnHLMw0+FA===" > example.bin.base64
echo "Incorrect padding usage:"
cat example.bin.base64
$BASE64 --mode decode --input-file example.bin.base64 --output-file /dev/stdout | xxd

echo "0rf76Gi7ugoL1nxC47kWILfRhWTLh\JgCa1aDt5Bm3mnWHC5spx1ubh2YkPf7IqKnHLMw0+FAA/A" > example.bin.base64
echo "Invalid symbol:"
cat example.bin.base64
$BASE64 --mode decode --input-file example.bin.base64 --output-file /dev/stdout | xxd
