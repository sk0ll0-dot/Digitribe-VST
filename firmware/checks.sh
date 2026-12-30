set -eu
flags="-no-pie -O1 -fsanitize=address,undefined -fno-sanitize-recover=all"
gcc $flags seq92.c -o seq && ./seq
gcc $flags -I. -Idsp/src/kernel -Idsp/src/modules/monosynth voice92.c -o voices && ./voices
gcc $flags -I. -Idsp/src/kernel -Idsp/src/modules/monosynth stress.c -o stress && ./stress
gcc $flags -I. -Idsp/src/kernel -Idsp/src/modules/monosynth packed95.c -o packed95 && ./packed95
