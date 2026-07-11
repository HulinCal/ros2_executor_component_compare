// Consumer lifecycle component.
// Subscribes to "processed_data", measures end-to-end latency (steady_clock
// now minus the stamp stored in data[0]) and prints throughput / latency
// statistics every second. A dedicated callback group is used so the stats
// timer and the subscription can run in parallel under the
// MultiThreadedExecutor.
#include <atomic>
#include <chrono>
#include <deque>
#include <memory>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

using namespace std::chrono_literals;
namespace optimized_pkg {

class ConsumerLifecycle : public rclcpp_lifecycle::LifecycleNode {
 public:
  ConsumerLifecycle(rclcpp::NodeOptions options)
      : rclcpp_lifecycle::LifecycleNode(
            "consumer",
            options.use_intra_process_comms(true)) {
    this->declare_parameter("topic", "processed_data");
    sub_cb_group_ = this->create_callback_group(
        rclcpp::CallbackGroupType::MutuallyExclusive);
    stats_cb_group_ = this->create_callback_group(
        rclcpp::CallbackGroupType::MutuallyExclusive);
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_configure(const rclcpp_lifecycle::State&) {
    std::string topic = this->get_parameter("topic").as_string();
    rclcpp::SubscriptionOptions sub_opts;
    sub_opts.callback_group = sub_cb_group_;
    sub_ = this->create_subscription<std_msgs::msg::Float64MultiArray>(
        topic, rclcpp::SensorDataQoS(),
        std::bind(&ConsumerLifecycle::on_msg, this, std::placeholders::_1),
        sub_opts);
    RCLCPP_INFO(this->get_logger(), "configured: topic=%s", topic.c_str());
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_activate(const rclcpp_lifecycle::State&) {
    start_ = std::chrono::steady_clock::now();
    last_report_ = start_;
    stats_timer_ = this->create_wall_timer(
        1s, std::bind(&ConsumerLifecycle::on_stats, this), stats_cb_group_);
    RCLCPP_INFO(this->get_logger(), "activated");
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_deactivate(const rclcpp_lifecycle::State&) {
    stats_timer_.reset();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_cleanup(const rclcpp_lifecycle::State&) {
    sub_.reset();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_shutdown(const rclcpp_lifecycle::State&) {
    stats_timer_.reset();
    sub_.reset();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

 private:
  void on_msg(const std_msgs::msg::Float64MultiArray::ConstSharedPtr msg) {
    if (msg->data.empty()) return;
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    double stamp_ns = msg->data[0];
    double now_ns = static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
    double lat_us = (now_ns - stamp_ns) / 1000.0;
    ++count_;
    latencies_us_.push_back(lat_us);
    if (latencies_us_.size() > 5000) latencies_us_.pop_front();
  }

  void on_stats() {
    auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - last_report_).count();
    size_t n = latencies_us_.size();
    double sum = 0.0, mn = 1e9, mx = -1e9;
    for (double v : latencies_us_) {
      sum += v;
      mn = std::min(mn, v);
      mx = std::max(mx, v);
    }
    double mean = n ? sum / n : 0.0;
    RCLCPP_INFO(this->get_logger(),
                "rate=%.1f Hz | n=%zu msgs | latency(us) mean=%.1f min=%.1f max=%.1f",
                count_ / dt, count_, mean, n ? mn : 0.0, n ? mx : 0.0);
    count_ = 0;
    last_report_ = now;
  }

  rclcpp::CallbackGroup::SharedPtr sub_cb_group_;
  rclcpp::CallbackGroup::SharedPtr stats_cb_group_;
  rclcpp::TimerBase::SharedPtr stats_timer_;
  rclcpp::Subscription<std_msgs::msg::Float64MultiArray>::SharedPtr sub_;
  std::chrono::steady_clock::time_point start_, last_report_;
  uint64_t count_{0};
  std::deque<double> latencies_us_;
};

}  // namespace optimized_pkg

RCLCPP_COMPONENTS_REGISTER_NODE(optimized_pkg::ConsumerLifecycle)
