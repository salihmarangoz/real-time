#!/bin/bash
# Downloads what REAL TIME needs beside the program: the film's data, 3.4 GB, once. Stop it whenever you like and start it again: it goes on where it was.
cd "$(dirname "$(readlink -f "$0")")" || exit 1; FROM=${REAL_TIME_FROM:-https://github.com/salihmarangoz/real-time/releases/download/v1.0}
end() { echo "$1" >&2; exit 1; }
for p in curl unzip sha256sum; do command -v $p > /dev/null || end "This needs $p. On Ubuntu: sudo apt install curl unzip"; done
mkdir -p assets && touch assets/parts.txt || end "Nothing can be written in this folder."
while read -r sum zipped full name <&3; do      # get-data.txt: every part's SHA-256, its size, the size of what is in it, its name
  grep -qx "$sum" assets/parts.txt && { echo "$name: already here"; continue; }
  size() { stat -c %s "$name.part" 2> /dev/null || echo 0; }
  [ $(($(df --output=avail -B1 . | tail -1) + $(size))) -gt $((zipped + full)) ] || end "Not enough space on this disk: $name needs $(((zipped + full) / 1000000000 + 1)) GB while it is unpacked."
  for try in 1 2; do
    echo "$name, $((zipped / 1000000)) MB"; still=0
    while [ "$(size)" -lt "$zipped" ]; do had=$(size)      # a connection that breaks is taken up again, as long as something still comes
      curl --fail --location --continue-at - --progress-bar --output "$name.part" "$FROM/$name" && break
      [ "$(size)" -gt "$had" ] && still=0 || still=$((still + 1)); [ $still -lt 5 ] || end "Nothing comes any more. Start get-data.sh again later: it goes on where it was."; sleep 3
    done
    echo "$sum  $name.part" | sha256sum --check --status && break
    rm -f "$name.part"; [ $try = 1 ] && echo "It didn't arrive whole: once more." || end "It didn't arrive whole. Please try again later."
  done
  unzip -o -q "$name.part" && echo "$sum" >> assets/parts.txt && rm -f "$name.part" || end "It couldn't be unpacked."
done 3< get-data.txt
echo "All is here."
