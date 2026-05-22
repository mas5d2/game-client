#!/bin/bash
# Regenerate C++ protobuf files from game-server schema.
# Run this any time messages.proto changes.
set -e

PROTOC="/tmp/protobuf-build/protobuf/build/protoc"
PROTO_SRC="/Users/msmith/game/server/proto/proto/messages.proto"
OUT_DIR="$(dirname "$0")"

"$PROTOC" \
  --cpp_out="$OUT_DIR" \
  --proto_path="$(dirname "$PROTO_SRC")" \
  messages.proto

# Rename .pb.cc so UE5 doesn't compile it directly.
# ProtobufImpl.cpp includes it inside THIRD_PARTY_INCLUDES_START/END
# to suppress UE5's strict warning flags.
mv "$OUT_DIR/messages.pb.cc" "$OUT_DIR/messages.pb.cc.nounity"

echo "Proto regenerated. Build the project to pick up changes."
