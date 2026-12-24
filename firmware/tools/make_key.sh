#!/bin/sh
# Creates the key that signs updates. Run once, then back up the file somewhere safe.
set -e
cd "$(dirname "$0")/.."
if [ -e keys/update_key.pem ]; then
  echo "keys/update_key.pem already exists. Nothing changed."
  exit 0
fi
mkdir -p keys
umask 077
openssl genrsa -out keys/update_key.pem 3072
echo
echo "Created firmware/keys/update_key.pem"
echo "BACK IT UP and keep it private. Devices only accept updates signed with this key: if it is"
echo "lost, devices already given away can never be updated wirelessly again."
