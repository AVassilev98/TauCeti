#!/bin/bash
# Usage: ./hash_directory.sh <directory> <output-file>

dir="$1"
output="$2"

local_output=`find "$dir" -type f -exec stat --format '%n %Y' {} + | sort | sha256sum | awk '{print $1}'`

if [ ! -f "$output" ] || ! cmp -s <(echo "$local_output") "$output"; then
    echo "Hash file is missing or contents differ. Rewriting..."
    echo "$local_output" > "$output"
else
    echo "Hash file exists and contents match."
fi
