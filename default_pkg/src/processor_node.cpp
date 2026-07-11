// Default processor: plain rclcpp::Node, standalone process, default
// SingleThreadedExecutor. Performs the same CPU-bound transform as the
// optimized variant.
#include <cmath>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

class ProcessorNode : public rclcpp::Node {
 public:
  ProcessorNode() : rclcpp::Node("processor") {
    this->declare_parameter("iterations", 20);
    this->declare_parameter("in_topic", "raw_data");
    this->declare_parameter("out_topic", "processed_data");
    iterations_ = static_cast<int>(this->get_parameter("iterations").as_int());
    std::string in_topic = this->get_parameter("in_topic").as_string();
    out_topic_ = this->get_parameter("out_topic").as_string();
    pub_ = this->create_publisher<std_msgs::msg::Float64MultiArray>(out_topic_, 10);
    sub_ = this->create_subscription<std_msgs::msg::Float64MultiArray>(
        in_topic, rclcpp::SensorDataQoS(),
        std::bind(&ProcessorNode::on_msg, this, std::placeholders::_1));
    RCLCPP_INFO(this->get_logger(), "started: iters=%d in=%s out=%s",
                iterations_, in_topic.c_str(), out_topic_.c_str());
  }

 private:
  void on_msg(const std_msgs::msg::Float64MultiArray::ConstSharedPtr msg) {
    auto out = std::make_unique<std_msgs::msg::Float64MultiArray>();
    out->data = msg->data;
    const double scale = 0.000001;
    for (int it = 0; it < iterations_; ++it) {
      for (size_t i = 1; i < out->data.size(); ++i) {
        double v = out->data[i] + static_cast<double>(it) * scale + static_cast<double>(i);
        out->data[i] = std::sin(v) * std::cos(v);
      }
    }
    pub_->publish(std::move(out));
  }

  rclcpp::Publisher<std_msgs::msg::Float64MultiArray>::SharedPtr pub_;
  rclcpp::Subscription<std_msgs::msg::Float64MultiArray>::SharedPtr sub_;
  int iterations_{20};
  std::string out_topic_;
};

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<ProcessorNode>());
  rclcpp::shutdown();
  return 0;
}
