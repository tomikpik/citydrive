# The compiler for the browser version: "make demo" builds this image once.
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends clang lld && rm -rf /var/lib/apt/lists/*
