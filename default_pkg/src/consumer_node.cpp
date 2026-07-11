// Default consumer: plain rclcpp::Node, standalone process, default
// SingleThreadedExecutor. Reports the same latency / throughput stats as
// the optimized variant so output is directly comparable.
#include <chrono>
#include <deque>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

using namespace std::chrono_literals;

class ConsumerNode : public rclcpp::Node {
 public:
  ConsumerNode() : rclcpp::Node("consumer") {
    this->declare_parameter("topic", "processed_data");
    std::string topic = this->get_parameter("topic").as_string();
    sub_ = this->create_subscription<std_msgs::msg::Float64MultiArray>(
        topic, rclcpp::SensorDataQoS(),
        std::bind(&ConsumerNode::on_msg, this, std::placeholders::_1));
    stats_timer_ = this->create_wall_timer(1s, std::bind(&ConsumerNode::on_stats, this));
    last_report_ = std::chrono::steady_clock::now();
    RCLCPP_INFO(this->get_logger(), "started: topic=%s", topic.c_str());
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

  rclcpp::TimerBase::SharedPtr stats_timer_;
  rclcpp::Subscription<std_msgs::msg::Float64MultiArray>::SharedPtr sub_;
  std::chrono::steady_clock::time_point last_report_;
  uint64_t count_{0};
  std::deque<double> latencies_us_;
};

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<ConsumerNode>());
  rclcpp::shutdown();
  return 0;
}
