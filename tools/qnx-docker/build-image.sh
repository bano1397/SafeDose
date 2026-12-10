#!/bin/bash
cd "$(dirname "$0")"
docker build -t qnx800-lean --platform linux/amd64 --build-arg USER_NAME="$(id -un)" --build-arg USER_ID="$(id -u)" .
