# Lean x86_64 Ubuntu build host for QNX SDP 8.0 on Apple Silicon (adapted from QNX's public docker-mac project on gitlab.com/qnx)
FROM --platform=linux/amd64 ubuntu:22.04
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends less \
    build-essential make git ca-certificates curl unzip file python3 \
    libgtk-3-0 libxtst6 libnss3 libasound2 openssh-client rsync \
    && rm -rf /var/lib/apt/lists/*
ARG USER_NAME
ARG USER_ID
RUN useradd --uid ${USER_ID} --create-home ${USER_NAME}
USER ${USER_NAME}
WORKDIR /work
CMD ["/bin/bash"]
