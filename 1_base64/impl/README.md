# base64 encoded-decoder

## Building binaries in Docker

```shell
docker build --output=out .
```

## Encoding

```shell
./out/bin/base64 --mode encode --input-file /dev/stdin --output-file /dev/stdout
```

## Decoding 

```shell
./out/bin/base64 --mode decode --input-file /dev/stdin --output-file /dev/stdout | xxd
```

## Program info

```shell
./out/bin/base64 --mode info --tables true
```
