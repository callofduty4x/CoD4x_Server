FROM quay.io/pypa/manylinux_2_28_i686

RUN echo "nameserver 8.8.8.8" > /etc/resolv.conf && dnf install -y nasm && dnf clean all

WORKDIR /workspace
