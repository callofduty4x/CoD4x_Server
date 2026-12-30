FROM quay.io/pypa/manylinux_2_28_i686

RUN dnf install -y dnf-plugins-core \
    && dnf config-manager --set-enabled powertools \
    && dnf install -y nasm \
    && dnf clean all

WORKDIR /workspace
