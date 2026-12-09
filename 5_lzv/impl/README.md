# lzw

## Building

```shell
make
```

Compiled variants selected using `OPTIONS`:

```shell
make OPTIONS="LZW_VARIABLE_INDEX_WIDTH DEBUG"
```

Options are documented below.

#### Compilation options

### `LZW_VARIABLE_INDEX_WIDTH` bool

Encode indexes using minimal require (bit) width at given point in encoded sequence.

### `DEBUG` bool

Print tons of printf-debugging messages.

## Compress

Available compression options are documented in [lzw.c DETAILED_USAGE](lzw.c).
Everything that is configurable will be represented in the file header for the decoder to receive.

```shell
./lzw -i $file
./lzw -i $file -o $file.lzw
./lzw -i $file -o $file.lzw --dictionary-size=$((2 ** 13))
./lzw -i $file -o $file.lzw -M -B
```

## Decompress

```shell
./lzw -d -i $file.lzw -o $file.decoded
```
