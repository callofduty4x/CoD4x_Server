FROM quay.io/pypa/manylinux_2_28_i686

RUN dnf update -y && dnf install -y nasm && dnf clean all

WORKDIR /workspace
