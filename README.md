# ROS2 执行器 / 组件容器 / 生命周期节点 性能对比实验

在完全相同的流水线任务下，对比两种 ROS2 工程方案的 **运行速度** 和 **内存消耗**：

| 方案 | 包名 | 特征 |
|------|------|------|
| **default** (基线) | `default_pkg` | 三个独立进程，每个使用默认 `SingleThreadedExecutor`，普通 `rclcpp::Node`，跨进程 DDS 通信 |
| **optimized** (优化) | `optimized_pkg` | 单一 `component_container` 进程，生命周期节点 (`LifecycleNode`)，进程内通信 (intra-process)，通过 launch 自动驱动 configure→activate |

---

## 1. 任务模型

三阶段流水线 **Producer → Processor → Consumer**：

```
Producer (定时器, 频率可调)
   │  std_msgs/Float64MultiArray (payload_size 个元素)
   ▼
Processor (CPU 计算, iterations 圈三角函数)
   │  std_msgs/Float64MultiArray
   ▼
Consumer (统计接收速率 & 端到端延迟)
```

- **Producer**：以 `rate_hz` 频率发布 `Float64MultiArray`，数组大小 = `payload_size`，每条消息盖时间戳。
- **Processor**：收到消息后做 `iterations` 轮 `sin/cos` 运算（模拟图像处理 / 点云滤波等 CPU 密集任务），转发结果。
- **Consumer**：每秒打印接收速率 (Hz) 和端到端延迟 (μs) 的 mean / min / max。

### 可调参数

| 参数 | 含义 | 示例值 |
|------|------|--------|
| `rate_hz` | Producer 发布频率 (Hz) | 200 / 500 / 2000 |
| `payload_size` | 消息数组元素个数 (每个 8 字节) | 256 / 1024 / 65536 |
| `iterations` | Processor 每条消息的 CPU 计算量 | 1 / 2 / 50 |

---

## 2. 两种方案的核心差异

| 维度 | default (基线) | optimized (优化) |
|------|---------------|-----------------|
| **进程数** | 3 个独立可执行文件 | 1 个 `component_container` |
| **节点类型** | `rclcpp::Node` | `rclcpp_lifecycle::LifecycleNode` |
| **执行器** | 每进程一个默认 `SingleThreadedExecutor` | 容器内一个 `SingleThreadedExecutor` |
| **通信路径** | DDS 跨进程（序列化 + 网络栈 / 共享内存传输） | 进程内通信（零拷贝共享指针） |
| **启动管理** | launch 直接拉起三个 Node | launch 拉起容器 → 加载组件 → 驱动生命周期 configure→activate |
| **内存开销** | 3 份 rclcpp 运行时 + 3 个 DDS participant | 1 份 rclcpp 运行时 + 1 个 DDS participant |

> **为什么用 SingleThreaded 而非 MultiThreaded？**
> 流水线中三个回调存在数据依赖（Processor 需等 Producer 发布，Consumer 需等 Processor 转发），MultiThreadedExecutor 无法带来并行收益，反而因线程调度和锁竞争引入额外开销。SingleThreadedExecutor 是此类顺序流水线的正确选择。

---

## 3. 构建

```bash
cd ~/ros2_learning/ros2_executor_component_compare

# 如果使用了 conda，先退出以免 Python 环境冲突
conda deactivate 2>/dev/null
export PATH=/usr/bin:/bin:/usr/local/bin:$PATH

source /opt/ros/jazzy/setup.bash
colcon build --symlink-install
source install/setup.bash
```

---

## 4. 运行

### 4.1 快速启动（手动观察）

```bash
# --- default 方案 ---
ros2 launch default_pkg default.launch.py \
    rate_hz:=500.0 payload_size:=1024 iterations:=20

# --- optimized 方案 ---
ros2 launch optimized_pkg optimized.launch.py \
    rate_hz:=500.0 payload_size:=1024 iterations:=20
```

Consumer 每秒输出一行统计，例如：
```
[consumer]: rate=500.0 Hz | n=500 msgs | latency(us) mean=1453.7 min=1208.3 max=3188.0
```

### 4.2 自动化批量对比

使用 `scripts/run_one.sh` 自动启动、采样内存/CPU、提取延迟，并写入 `/tmp/all_results.txt`：

```bash
# 用法: ./scripts/run_one.sh <tag> <pkg> <launch> <rate> <payload> <iters> <secs>
./scripts/run_one.sh default   default_pkg   default.launch.py   500 1024 50 8
./scripts/run_one.sh optimized optimized_pkg optimized.launch.py 500 1024 50 8

# 查看汇总
cat /tmp/all_results.txt
```

输出格式：`tag rate payload iters RSS_mean(MB) CPU_mean(%) recv_rate(Hz) lat_mean(us) lat_min(us) lat_max(us)`

### 4.3 运行完整三组对比

```bash
# 通信密集型（小消息、高频、轻计算）
./scripts/run_one.sh default   default_pkg   default.launch.py   2000 256   1 8
./scripts/run_one.sh optimized optimized_pkg optimized.launch.py 2000 256   1 8

# 计算密集型（中等消息、中频、重计算）
./scripts/run_one.sh default   default_pkg   default.launch.py   500  1024 50 8
./scripts/run_one.sh optimized optimized_pkg optimized.launch.py 500  1024 50 8

# 大消息型（大 payload、低频、轻计算）
./scripts/run_one.sh default   default_pkg   default.launch.py   200  65536 2 8
./scripts/run_one.sh optimized optimized_pkg optimized.launch.py 200  65536 2 8
```

### 4.4 辅助脚本

| 脚本 | 用途 |
|------|------|
| `scripts/run_one.sh` | 运行单个方案并采集 RSS、CPU、延迟指标 |
| `scripts/snap_mem.sh` | 快速快照当前流水线进程的 RSS |
| `scripts/diag.sh` | 诊断进程内通信是否启用 |
| `scripts/measure.py` | 持续采样进程内存与 CPU |
| `scripts/compare.py` | 格式化对比两组测量结果 |

---

## 5. 实测结果

测试环境：ROS2 Jazzy, Linux, 24-core CPU。每组采样 8 秒稳态数据。

### 5.1 测试一：通信密集型（payload=256, rate=2000Hz, iters=1）

| 指标 | default | optimized | 提升 |
|------|---------|-----------|------|
| 内存 (RSS) | 48.2 MB | 20.1 MB | **2.4×** |
| CPU | 62.4% | 8.9% | **7.0×** |
| 接收速率 | 2000.0 Hz | 2000.0 Hz | 持平 |
| 延迟均值 | 269.1 μs | 34.4 μs | **7.8×** |
| 延迟最小 | 174.3 μs | 30.3 μs | **5.8×** |
| 延迟最大 | 502.3 μs | 78.0 μs | **6.4×** |

> 小消息高频场景下 DDS 序列化/反序列化和跨进程调度开销占总延迟的绝大部分，进程内通信直接以共享指针传递，延迟降低近 8 倍。

### 5.2 测试二：计算密集型（payload=1024, rate=500Hz, iters=50）

| 指标 | default | optimized | 提升 |
|------|---------|-----------|------|
| 内存 (RSS) | 48.4 MB | 20.0 MB | **2.4×** |
| CPU | 87.9% | 26.4% | **3.3×** |
| 接收速率 | 499.0 Hz | 499.8 Hz | 持平 |
| 延迟均值 | 1707.9 μs | 1453.7 μs | **1.17×** |
| 延迟最小 | 1383.7 μs | 1208.3 μs | **1.15×** |
| 延迟最大 | 5582.0 μs | 3188.0 μs | **1.75×** |

> 计算密集场景下 CPU 计算时间占主导，通信开销占比下降，延迟提升幅度减小。但 CPU 总使用率仍降低 3.3 倍（省去了序列化和 DDS 栈开销），内存优势不变。

### 5.3 测试三：大消息型（payload=65536, rate=200Hz, iters=2）

| 指标 | default | optimized | 提升 |
|------|---------|-----------|------|
| 内存 (RSS) | 57.5 MB | 21.3 MB | **2.7×** |
| CPU | 113.7% | 26.4% | **4.3×** |
| 接收速率 | 200.0 Hz | 200.0 Hz | 持平 |
| 延迟均值 | 5492.0 μs | 3638.3 μs | **1.51×** |
| 延迟最小 | 4434.2 μs | 3165.3 μs | **1.40×** |
| 延迟最大 | 32257.3 μs | 5638.3 μs | **5.72×** |

> 大消息 (512 KB) 场景下 DDS 需要序列化/拷贝大量数据，进程内通信零拷贝传递共享指针，CPU 降低 4.3 倍，延迟最大值降低 5.7 倍（尾部延迟改善显著）。

---

## 6. 效率提升总结

### 内存消耗

| 场景 | default | optimized | 节省 |
|------|---------|-----------|------|
| 通信密集 | 48.2 MB | 20.1 MB | **58%** |
| 计算密集 | 48.4 MB | 20.0 MB | **59%** |
| 大消息 | 57.5 MB | 21.3 MB | **63%** |

内存节省约 **58%–63%**，来源于：
- 单进程共享 rclcpp/rmw 运行时（省去 2 份库内存）
- 单个 DDS participant（省去 2 个 participant 的发现/心跳缓冲区）
- 进程内通信不需要 DDS 序列化缓冲区

### CPU 使用率

| 场景 | default | optimized | 节省 |
|------|---------|-----------|------|
| 通信密集 | 62.4% | 8.9% | **86%** |
| 计算密集 | 87.9% | 26.4% | **70%** |
| 大消息 | 113.7% | 26.4% | **77%** |

CPU 节省 **70%–86%**，来源于：
- 无序列化/反序列化（零拷贝共享指针）
- 无 DDS 中间层处理（发现、QoS、可靠性重传等）
- 单进程内调度开销更低

### 端到端延迟

| 场景 | default | optimized | 提升 |
|------|---------|-----------|------|
| 通信密集 | 269 μs | 34 μs | **7.8×** |
| 计算密集 | 1708 μs | 1454 μs | **1.17×** |
| 大消息 | 5492 μs | 3638 μs | **1.51×** |

- 小消息高频场景提升最显著（**7.8×**），因为通信开销占总延迟比例最高
- 计算密集场景提升较小（**1.17×**），因为 CPU 计算时间占主导
- 大消息场景提升明显（**1.51×**），且尾部延迟（max）改善 **5.7×**

### 吞吐量

三种场景下两种方案均能达到目标速率，说明在当前参数范围内吞吐量不是瓶颈。在更高频率或更大消息时，default 方案会先因 CPU 或 DDS 带宽饱和而丢消息。

---

## 7. 目录结构

```
ros2_executor_component_compare/
├── default_pkg/                 # 基线方案
│   ├── src/
│   │   ├── producer_node.cpp    # 普通节点, 独立进程
│   │   ├── processor_node.cpp
│   │   └── consumer_node.cpp
│   ├── launch/
│   │   └── default.launch.py
│   ├── CMakeLists.txt
│   └── package.xml
├── optimized_pkg/               # 优化方案
│   ├── src/
│   │   ├── producer_component.cpp    # 生命周期组件, 进程内通信
│   │   ├── processor_component.cpp
│   │   └── consumer_component.cpp
│   ├── launch/
│   │   └── optimized.launch.py       # 组件容器 + 生命周期驱动
│   ├── CMakeLists.txt
│   └── package.xml
├── scripts/
│   ├── run_one.sh               # 自动化运行+采样
│   ├── snap_mem.sh              # 内存快照
│   ├── diag.sh                  # 诊断工具
│   ├── measure.py               # 持续采样
│   └── compare.py               # 结果对比
└── README.md
```

---

## 8. 如何复现

```bash
# 1. 构建
cd ~/ros2_learning/ros2_executor_component_compare
conda deactivate 2>/dev/null
export PATH=/usr/bin:/bin:/usr/local/bin:$PATH
source /opt/ros/jazzy/setup.bash
colcon build --symlink-install
source install/setup.bash

# 2. 运行三组对比（每组先 default 后 optimized）
rm -f /tmp/all_results.txt

# 测试一: 通信密集
./scripts/run_one.sh default   default_pkg   default.launch.py   2000 256   1 8
./scripts/run_one.sh optimized optimized_pkg optimized.launch.py 2000 256   1 8

# 测试二: 计算密集
./scripts/run_one.sh default   default_pkg   default.launch.py   500  1024 50 8
./scripts/run_one.sh optimized optimized_pkg optimized.launch.py 500  1024 50 8

# 测试三: 大消息
./scripts/run_one.sh default   default_pkg   default.launch.py   200  65536 2 8
./scripts/run_one.sh optimized optimized_pkg optimized.launch.py 200  65536 2 8

# 3. 查看结果
cat /tmp/all_results.txt
```

结果文件每行格式：
```
tag rate payload iters RSS_mean(MB) CPU_mean(%) recv_rate(Hz) lat_mean(us) lat_min(us) lat_max(us)
```
