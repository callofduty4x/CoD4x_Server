FROM quay.io/pypa/manylinux_2_28_i686

RUN sleep 10 # Arbitary sleep to get networking up
RUN dnf update -y && dnf install -y nasm && dnf clean all

WORKDIR /workspace
