#!/bin/bash
NAMESPACE="${1:-codebase_b1695_app}"
docker build -t "$NAMESPACE" .