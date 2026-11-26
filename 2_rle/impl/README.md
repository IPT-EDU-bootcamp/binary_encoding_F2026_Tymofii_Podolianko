# RLE encoder-decoder

## Building

### Host:

```shell
make
```

### Docker:

```shell
docker build --output=out .
```

Docker builds are `-static`.

## Encoding

```shell
rle                            # stdin to stdout
rle file                       # file to file.rle
rle input-file output-file     # input-file to output-file
```

## Decoding

```shell
rle -d                         # stdin to stdout
rle -d file                    # file to stdout
rle -d input-file output-file  # input-file to output-file
```

## Program help

```shell
rle --help
```
