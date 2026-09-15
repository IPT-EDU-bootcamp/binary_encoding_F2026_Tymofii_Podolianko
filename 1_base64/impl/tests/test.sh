#!/usr/bin/env bash

CMD='zig build run --error-style minimal --summary none --'

encode_to() {
    $CMD --mode encode --input-file "$1" --output-file "$2"
}

decode_to() {
    $CMD --mode decode --input-file "$1" --output-file "$2"
}

encode_to_null() {
    encode_to "$1" /dev/null
}

decode_to_null() {
    decode_to "$1" /dev/null
}

testcase_name() {
    echo "${1%_*}"
}

HERE="$(dirname $0)"

TMP_OUT="$(mktemp)"

on_exit() {
    rm -- "$TMP_OUT"
}

trap on_exit EXIT

for base64_success_case in "$HERE"/decoding/*.base64; do
    if ! decode_to "$base64_success_case" "$TMP_OUT"; then
        echo "$base64_success_case won't decode"
        continue
    fi
    if ! cmp "$TMP_OUT" "$HERE/bin/$(testcase_name $(basename "$base64_success_case")).bin"; then
        echo "$base64_success_case decoded incorrectly"
        continue
    fi
done

for base64_success_case in "$HERE"/warning/*.base64; do
    STDERR="$(decode_to "$base64_success_case" "$TMP_OUT" 2>&1 >/dev/null)"
    DECODE_EXIT_CODE=$?
    if [ -z "$STDERR" ]; then
        echo "$base64_success_case didn't print warning"
    fi
    if (($DECODE_EXIT_CODE != 0)); then
        echo "$base64_success_case won't decode"
        continue
    fi
    if ! cmp "$TMP_OUT" "$HERE/bin/$(testcase_name $(basename "$base64_success_case")).bin"; then
        echo "$base64_success_case decoded incorrectly"
        continue
    fi
done

for case in "$HERE"/decoding_failing/*.base64; do
    if decode_to "$case" "$TMP_OUT" 2>/dev/null; then
        echo "$case didn't fail"
        continue
    fi
done
