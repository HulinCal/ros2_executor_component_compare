// Processor lifecycle component.
// Subscribes to "raw_data", applies a CPU-bound transform (repeated sin/cos
// over the payload) and republishes on "processed_data".
//
// It uses a dedicated callback group so the heavy subscription callback can
// run concurrently with the producer timer when the MultiThreadedExecutor
// is used by the container.
#include <chrono>
#include <cmath>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "std_msgs/msg/float64_multi_array.hpp"

namespace optimized_pkg {

class ProcessorLifecycle : public rclcpp_lifecycle::LifecycleNode {
 public:
  ProcessorLifecycle(rclcpp::NodeOptions options)
      : rclcpp_lifecycle::LifecycleNode(
            "processor",
            options.use_intra_process_comms(true)) {
    this->declare_parameter("iterations", 20);  // CPU work knob
    this->declare_parameter("in_topic", "raw_data");
    this->declare_parameter("out_topic", "processed_data");
    // Reentrant group lets the callback run on its own executor thread.
    cb_group_ = this->create_callback_group(
        rclcpp::CallbackGroupType::MutuallyExclusive);
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_configure(const rclcpp_lifecycle::State&) {
    iterations_ = static_cast<int>(this->get_parameter("iterations").as_int());
    in_topic_ = this->get_parameter("in_topic").as_string();
    out_topic_ = this->get_parameter("out_topic").as_string();
    pub_ = this->create_publisher<std_msgs::msg::Float64MultiArray>(out_topic_, 10);
    rclcpp::SubscriptionOptions sub_opts;
    sub_opts.callback_group = cb_group_;
    sub_ = this->create_subscription<std_msgs::msg::Float64MultiArray>(
        in_topic_, rclcpp::SensorDataQoS(),
        std::bind(&ProcessorLifecycle::on_msg, this, std::placeholders::_1),
        sub_opts);
    RCLCPP_INFO(this->get_logger(),
                "configured: iters=%d in=%s out=%s",
                iterations_, in_topic_.c_str(), out_topic_.c_str());
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_activate(const rclcpp_lifecycle::State&) {
    pub_->on_activate();
    RCLCPP_INFO(this->get_logger(), "activated");
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_deactivate(const rclcpp_lifecycle::State&) {
    pub_->on_deactivate();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_cleanup(const rclcpp_lifecycle::State&) {
    sub_.reset();
    pub_.reset();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_shutdown(const rclcpp_lifecycle::State&) {
    sub_.reset();
    pub_.reset();
    return rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn::SUCCESS;
  }

 private:
  void on_msg(const std_msgs::msg::Float64MultiArray::ConstSharedPtr msg) {
    auto out = std::make_unique<std_msgs::msg::Float64MultiArray>();
    out->data = msg->data;  // keep the stamp in data[0] untouched
    const double scale = 0.000001;
    for (int it = 0; it < iterations_; ++it) {
      for (size_t i = 1; i < out->data.size(); ++i) {
        double v = out->data[i] + static_cast<double>(it) * scale + static_cast<double>(i);
        out->data[i] = std::sin(v) * std::cos(v);
      }
    }
    pub_->publish(std::move(out));
  }

  rclcpp::CallbackGroup::SharedPtr cb_group_;
  rclcpp_lifecycle::LifecyclePublisher<std_msgs::msg::Float64MultiArray>::SharedPtr pub_;
  rclcpp::Subscription<std_msgs::msg::Float64MultiArray>::SharedPtr sub_;
  int iterations_{20};
  std::string in_topic_, out_topic_;
};

}  // namespace optimized_pkg

RCLCPP_COMPONENTS_REGISTER_NODE(optimized_pkg::ProcessorLifecycle)
