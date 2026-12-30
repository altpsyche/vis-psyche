# Packaging/check/check.sh
# Chapter 73f: Release 0.1 — what somebody does after the download, on a computer that has never seen the engine
set -e
tar -C /opt -xf "/out/$NAME-linux-x64.tar.xz"
cp -r /source/Examples/Street /tmp/street
"/opt/$NAME/bin/Editor" --export Release /tmp/street/Street.vizproject --to /tmp/export
ls /tmp/export/*/libStreet.so
