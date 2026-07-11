"""Launch the optimized pipeline.

Brings up a single component container (SingleThreaded executor) and loads
the three lifecycle components into it with intra-process communication
enabled, then drives the configure -> activate lifecycle transitions.

Comparison notes (see README.md):
  * one process for all three nodes  -> lower total RSS (shared libraries,
                                        single stack/heap, one DDS participant)
  * SingleThreadedExecutor           -> correct choice for a sequential
                                        pipeline (producer->processor->consumer);
                                        avoids thread-scheduling overhead that
                                        a MultiThreadedExecutor would introduce
                                        on a many-core machine
  * intra-process comms              -> messages are passed as shared pointers
                                        inside the process, no serialization
                                        / DDS round-trip
  * lifecycle nodes                  -> deterministic startup ordering and
                                        clean shutdown
"""

from launch import LaunchDescription
from launch.actions import (
    DeclareLaunchArgument,
    ExecuteProcess,
    TimerAction,
    LogInfo,
)
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import ComposableNodeContainer
from launch_ros.descriptions import ComposableNode
from launch_ros.parameter_descriptions import ParameterValue
import lifecycle_msgs.msg


def _composable(name, plugin, parameters):
    return ComposableNode(
        package="optimized_pkg",
        plugin=plugin,
        name=name,
        parameters=[parameters],
        # extra_arguments is for the component factory itself; this is
        # where intra-process comms must be requested.
        extra_arguments=[{"use_intra_process_comms": True}],
    )


def _set_state(node, state_id):
    """Return an ExecuteProcess that drives a lifecycle transition."""
    return ExecuteProcess(
        cmd=["ros2", "lifecycle", "set", f"/{node}", str(state_id)],
        output="screen",
        condition=IfCondition(LaunchConfiguration("auto_activate")),
    )


def generate_launch_description():
    rate = LaunchConfiguration("rate_hz")
    payload = LaunchConfiguration("payload_size")
    iters = LaunchConfiguration("iterations")

    container = ComposableNodeContainer(
        name="optimized_container",
        namespace="",
        package="rclcpp_components",
        executable="component_container",  # SingleThreaded executor (correct for a sequential pipeline)
        composable_node_descriptions=[
            _composable(
                "producer",
                "optimized_pkg::ProducerLifecycle",
                {
                    "rate_hz": ParameterValue(rate, value_type=float),
                    "payload_size": ParameterValue(payload, value_type=int),
                },
            ),
            _composable(
                "processor",
                "optimized_pkg::ProcessorLifecycle",
                {"iterations": ParameterValue(iters, value_type=int)},
            ),
            _composable(
                "consumer",
                "optimized_pkg::ConsumerLifecycle",
                {},
            ),
        ],
        output="screen",
    )

    # Drive lifecycle transitions: configure all nodes simultaneously,
    # wait for completion, then activate all simultaneously.
    C = lifecycle_msgs.msg.Transition.TRANSITION_CONFIGURE
    A = lifecycle_msgs.msg.Transition.TRANSITION_ACTIVATE

    transitions = TimerAction(
        period=5.0,  # wait for all components to be loaded & registered
        actions=[
            LogInfo(msg="== configuring lifecycle nodes =="),
            _set_state("producer", C),
            _set_state("processor", C),
            _set_state("consumer", C),
            TimerAction(
                period=3.0,  # wait for all configure commands to finish
                actions=[
                    LogInfo(msg="== activating lifecycle nodes =="),
                    _set_state("producer", A),
                    _set_state("processor", A),
                    _set_state("consumer", A),
                ],
            ),
        ],
    )

    return LaunchDescription(
        [
            DeclareLaunchArgument("rate_hz", default_value="1000.0"),
            DeclareLaunchArgument("payload_size", default_value="1024"),
            DeclareLaunchArgument("iterations", default_value="20"),
            DeclareLaunchArgument(
                "auto_activate", default_value="true",
                description="If true, configure+activate lifecycle nodes automatically"),
            container,
            transitions,
        ]
    )
