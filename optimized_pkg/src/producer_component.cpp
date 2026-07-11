// Producer lifecycle component.
// Publishes a Float64MultiArray of fixed size at a configurable rate,
// stamping each message with a steady_clock time used for end-to-end
// latency measurement downstream.
#include <chrono>
#include <memory>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

using namespace std::chrono_literals;
namespace optimized_pkg {

class ProducerLifecycle : public rclcpp_lifecycle::LifecycleNode {
 public:
  ProducerLifecycle(rclcpp::NodeOptions options)
      : rclcpp_lifecycle::LifecycleNode(
            "producer",
            options.use_intra_process_comms(true)) {
    // Declare parameters so the experiment is tunable from launch / CLI.
    this->declare_parameter("rate_hz", 1000.0);
    this->declare_parameter("payload_size", 1024);
    this->declare_parameter("topic", "raw_data");
    // Dedicated callback group for the timer.
    cb_group_ = this->create_callback_group(
        rclcpp::CallbackGroupType::MutuallyExclusive);
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_configure(const rclcpp_lifecycle::State&) {
    rate_hz_ = this->get_parameter("rate_hz").as_double();
    payload_size_ = static_cast<size_t>(this->get_parameter("payload_size").as_int());
    std::string topic = this->get_parameter("topic").as_string();

    pub_ = this->create_publisher<std_msgs::msg::Float64MultiArray>(topic, 10);
    RCLCPP_INFO(this->get_logger(),
                "configured: rate=%.1f Hz payload=%zu topic=%s",
                rate_hz_, payload_size_, topic.c_str());
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_activate(const rclcpp_lifecycle::State&) {
    // Pre-fill payload so the timer only does the publish.
    msg_ = std::make_unique<std_msgs::msg::Float64MultiArray>();
    msg_->data.resize(payload_size_, 0.0);
    auto period = std::chrono::duration<double>(1.0 / rate_hz_);
    timer_ = this->create_wall_timer(
        std::chrono::duration_cast<std::chrono::nanoseconds>(period),
        std::bind(&ProducerLifecycle::on_timer, this), cb_group_);
    pub_->on_activate();
    RCLCPP_INFO(this->get_logger(), "activated");
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_deactivate(const rclcpp_lifecycle::State&) {
    timer_.reset();
    pub_->on_deactivate();
    RCLCPP_INFO(this->get_logger(), "deactivated");
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_cleanup(const rclcpp_lifecycle::State&) {
    pub_.reset();
    msg_.reset();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_shutdown(const rclcpp_lifecycle::State&) {
    timer_.reset();
    pub_.reset();
    msg_.reset();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

 private:
  void on_timer() {
    // Stamp the first element with a monotonic nanosecond timestamp.
    // Consumer compares against its own steady_clock to compute latency.
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    msg_->data[0] = static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
    pub_->publish(std::move(msg_));
    // Re-create the unique_ptr buffer for the next tick (keeps allocation
    // pattern comparable to the default package, which allocates per message).
    msg_ = std::make_unique<std_msgs::msg::Float64MultiArray>();
    msg_->data.resize(payload_size_, 0.0);
  }

  rclcpp::CallbackGroup::SharedPtr cb_group_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp_lifecycle::LifecyclePublisher<std_msgs::msg::Float64MultiArray>::SharedPtr pub_;
  std::unique_ptr<std_msgs::msg::Float64MultiArray> msg_;
  double rate_hz_{1000.0};
  size_t payload_size_{1024};
};

}  // namespace optimized_pkg

// Component registration macro.
RCLCPP_COMPONENTS_REGISTER_NODE(optimized_pkg::ProducerLifecycle)
