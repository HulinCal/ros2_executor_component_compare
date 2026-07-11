#!/usr/bin/env bash
# Quick one-shot memory snapshot for a given launch.
# Usage: ./snap_mem.sh <tag> <launch_package> <launch_file> [extra args...]
set -u
TAG="$1"; PKG="$2"; LF="$3"; shift 3
EXTRA="$@"

source /opt/ros/jazzy/setup.bash
source install/setup.bash 2>/dev/null

ros2 launch "$PKG" "$LF" $EXTRA > "/tmp/launch_${TAG}.log" 2>&1 &
LAUNCH_PID=$!
# wait for startup + lifecycle activation (optimized needs ~5s)
sleep 8
echo "=== $TAG ==="
if [ "$PKG" = "optimized_pkg" ]; then
  # 'component_container_mt' is truncated by ps to 'component_conta'
  MATCH="component_conta"
else
  MATCH="producer_node|processor_node|consumer_node"
fi
ps -eo rss,comm | grep -E "$MATCH" | awk -v tag="$TAG" '
  { sum+=$1; n++; print "  pid line: "$0 }
  END { printf("[%s] processes=%d  TOTAL RSS = %.1f MB\n", tag, n, sum/1024) }'
kill $LAUNCH_PID 2>/dev/null
pkill -f "$PKG" 2>/dev/null
sleep 1
echo "done"
