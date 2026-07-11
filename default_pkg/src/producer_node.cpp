// Default producer: a plain rclcpp::Node running as a standalone process
// under the default SingleThreadedExecutor. Publishes the same payload
// layout as the optimized variant so results are directly comparable.
#include <chrono>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

using namespace std::chrono_literals;

class ProducerNode : public rclcpp::Node {
 public:
  ProducerNode() : rclcpp::Node("producer") {
    this->declare_parameter("rate_hz", 1000.0);
    this->declare_parameter("payload_size", 1024);
    this->declare_parameter("topic", "raw_data");
    double rate = this->get_parameter("rate_hz").as_double();
    payload_size_ = static_cast<size_t>(this->get_parameter("payload_size").as_int());
    std::string topic = this->get_parameter("topic").as_string();
    pub_ = this->create_publisher<std_msgs::msg::Float64MultiArray>(topic, 10);
    auto period = std::chrono::duration<double>(1.0 / rate);
    timer_ = this->create_wall_timer(
        std::chrono::duration_cast<std::chrono::nanoseconds>(period),
        std::bind(&ProducerNode::on_timer, this));
    RCLCPP_INFO(this->get_logger(), "started: rate=%.1f Hz payload=%zu", rate, payload_size_);
  }

 private:
  void on_timer() {
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    auto msg = std::make_unique<std_msgs::msg::Float64MultiArray>();
    msg->data.resize(payload_size_, 0.0);
    msg->data[0] = static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
    pub_->publish(std::move(msg));
  }

  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::Publisher<std_msgs::msg::Float64MultiArray>::SharedPtr pub_;
  size_t payload_size_{1024};
};

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  // Default SingleThreadedExecutor.
  rclcpp::spin(std::make_shared<ProducerNode>());
  rclcpp::shutdown();
  return 0;
}
