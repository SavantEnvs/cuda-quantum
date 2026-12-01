# syntax=docker/dockerfile:1.7
#
# Commit image for cuda-quantum. The fuzzed code is the runtime's untrusted-input decoders
# (RecordLogParser, AnalogHamiltonian JSON) and the self-contained math/gf2 library. They need
# only fmt + spdlog (git submodules, absent from the checkout) and the vendored tpls/json, so
# those two are fetched once, pinned to the submodule commits, into /opt/toolchains/deps.
#
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile --build-arg COMMIT=$(git rev-parse HEAD) -t cuda-quantum .
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# fmt / spdlog at the exact commits upstream's tpls/ submodules pin (header-only use).
USER root
ARG FMT_REV=fc8d07cfe54ba9f5019453dfdb112491246ee017
ARG FMT_SHA256=75757b333d6d92e05bc25f15628804b5b74567e6e89a044cc9fedc39a0f33b09
ARG SPDLOG_REV=287333ee00555aaece5a5cf6acc9040563c6f642
ARG SPDLOG_SHA256=695329d8055acaf8f1720390ef9ef83d725bfc06bc4bef850454e3ef744d9037
RUN set -e; \
    fetch() { name=$1 repo=$2 rev=$3 sha=$4; d=/opt/toolchains/deps/$name-$rev; mkdir -p "$d/src"; \
      curl -fsSL -o /tmp/$name.tgz https://github.com/$repo/archive/$rev.tar.gz; \
      echo "$sha  /tmp/$name.tgz" | sha256sum -c -; \
      tar -xzf /tmp/$name.tgz --strip-components=1 -C "$d/src"; rm -f /tmp/$name.tgz; \
      ln -s src/include "$d/include"; chmod -R a+rX "$d"; }; \
    fetch fmt fmtlib/fmt "$FMT_REV" "$FMT_SHA256"; \
    fetch spdlog gabime/spdlog "$SPDLOG_REV" "$SPDLOG_SHA256"
ENV CQ_FMT_INCLUDE=/opt/toolchains/deps/fmt-fc8d07cfe54ba9f5019453dfdb112491246ee017/include \
    CQ_SPDLOG_INCLUDE=/opt/toolchains/deps/spdlog-287333ee00555aaece5a5cf6acc9040563c6f642/include

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh — repo ships no functional tests"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
