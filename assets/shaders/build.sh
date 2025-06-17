#!/usr/bin/env bash

echo_cmd() {
    echo "$@"
    "$@"
}

opts=$(getopt -o "" --long clean -- "$@")

## Reset the positional parameters to the parsed options
eval set -- "$opts"

clean=false

## Process the options
for opt; do
  case "$opt" in
    --clean)
      clean=true
      shift
      ;;
  esac
done

shopt -s nullglob  # ensure that globs expand to nothing if no match

for ext in vert tesc tese geom frag comp; do
    for src_file in *."$ext"; do
        if [ "$clean" = true ]; then
            echo_cmd rm "$src_file.spv"
        else
            echo_cmd glslc --target-env=vulkan1.4 -o "$src_file.spv" "$src_file"
        fi
    done
done
