# BWT & MTF

## Building

Makefile allows to produce a static library of all functions:

```shell
make libtransforms.a
```

There are OPTIONS avialble that configure the compiled artifact:

```shell
make OPTIONS="DEBUG"
```

All options are documented below.

### `DEBUG` bool

Print tons of printf-debugging messages.
