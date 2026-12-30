set -eu
inc="-I. -Idsp/src/kernel -Idsp/src/modules/monosynth"
gcc -O2 -fwrapv -shared -fPIC $inc render96.c -o render96.so
gcc -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -DTEST96 $inc render96.c -o test96
./test96
