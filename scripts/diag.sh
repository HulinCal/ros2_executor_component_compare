#!/usr/bin/env bash
# Diagnose whether intra-process comms is active for the optimized pipeline.
source /opt/ros/jazzy/setup.bash
source install/setup.bash 2>/dev/null
ros2 launch optimized_pkg optimized.launch.py rate_hz:=500.0 payload_size:=1024 > /tmp/o_check.log 2>&1 &
LP=$!
sleep 7
echo "=== /raw_data ==="
ros2 topic info /raw_data -v 2>&1
echo "=== /processed_data ==="
ros2 topic info /processed_data -v 2>&1
kill $LP 2>/dev/null
pkill -f optimized_pkg 2>/dev/null
sleep 1
echo "done"
