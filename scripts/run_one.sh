#!/usr/bin/env bash
# Run one variant for a fixed duration and capture:
#   - mean RSS (MB) of the pipeline processes
#   - mean CPU% (one core = 100%) of the pipeline processes
#   - last latency/throughput line from the consumer log
# Usage: ./run_one.sh <tag> <pkg> <launch> <rate> <payload> <iters> <secs>
set +u
source /opt/ros/jazzy/setup.bash
source install/setup.bash 2>/dev/null
set -u
TAG="$1"; PKG="$2"; LF="$3"; RATE="$4"; PAYLOAD="$5"; ITERS="$6"; SECS="$7"

if [ "$PKG" = "optimized_pkg" ]; then
  MATCH="component_conta"
  WARMUP=12  # lifecycle sequence: 4s + 1s + 1s + 2s + 1s + 1s = ~10s
else
  MATCH="producer_node|processor_node|consumer_node"
  WARMUP=3
fi

LOG="/tmp/run_${TAG}.log"
: > "$LOG"
ros2 launch "$PKG" "$LF" rate_hz:=$RATE payload_size:=$PAYLOAD iterations:=$ITERS > "$LOG" 2>&1 &
LP=$!

# wait for startup (+ lifecycle activation for optimized)
sleep $WARMUP

# sample RSS and CPU over the steady-state window
RSS_SUM=0
CPU_SUM=0
SAMPLES=0
END=$(( $(date +%s) + SECS ))
while [ "$(date +%s)" -lt "$END" ]; do
  RSS=$(ps -eo rss,comm | grep -E "$MATCH" | awk '{s+=$1} END{print s+0}')
  PCPU=$(ps -eo pcpu,comm | grep -E "$MATCH" | awk '{s+=$1} END{print s+0}')
  RSS_SUM=$((RSS_SUM + RSS))
  CPU_SUM=$(awk "BEGIN{print $CPU_SUM + $PCPU}")
  SAMPLES=$((SAMPLES + 1))
  sleep 1
done

RSS_MEAN=$(awk "BEGIN{printf \"%.1f\", $RSS_SUM / $SAMPLES / 1024}")
CPU_MEAN=$(awk "BEGIN{printf \"%.1f\", $CPU_SUM / $SAMPLES}")

kill $LP 2>/dev/null
pkill -f "$PKG" 2>/dev/null
sleep 1

# grab the last consumer stats line: it contains both "rate=" and "latency"
LAT=$(grep -E "latency\(us\)" "$LOG" | tail -1)
RATE_RECV=$(echo "$LAT" | grep -oE "rate=[0-9.]+" | head -1 | cut -d= -f2)
LAT_MEAN=$(echo "$LAT"  | grep -oE "mean=[0-9.]+" | head -1 | cut -d= -f2)
LAT_MIN=$(echo "$LAT"   | grep -oE "min=[0-9.]+"  | head -1 | cut -d= -f2)
LAT_MAX=$(echo "$LAT"   | grep -oE "max=[0-9.]+"  | head -1 | cut -d= -f2)

echo "[$TAG] rate=${RATE}Hz payload=${PAYLOAD} iters=${ITERS}"
echo "      RSS_mean=${RSS_MEAN} MB  CPU_mean=${CPU_MEAN}% (of one core)"
echo "      recv_rate=${RATE_RECV}Hz  latency(us) mean=${LAT_MEAN} min=${LAT_MIN} max=${LAT_MAX}"
echo "$TAG $RATE $PAYLOAD $ITERS $RSS_MEAN $CPU_MEAN $RATE_RECV $LAT_MEAN $LAT_MIN $LAT_MAX" >> /tmp/all_results.txt
