"""Launch the default (baseline) pipeline.

Three standalone executables, each in its own process, each using the
default SingleThreadedExecutor. Communication crosses process boundaries
via DDS.
"""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    rate = LaunchConfiguration("rate_hz")
    payload = LaunchConfiguration("payload_size")
    iters = LaunchConfiguration("iterations")

    producer = Node(
        package="default_pkg",
        executable="producer_node",
        name="producer",
        # ParameterValue with explicit type avoids "integer vs double" crashes
        # when the user passes rate_hz:=2000 (no decimal point) on the CLI.
        parameters=[
            {"rate_hz": ParameterValue(rate, value_type=float)},
            {"payload_size": ParameterValue(payload, value_type=int)},
        ],
        output="screen",
    )
    processor = Node(
        package="default_pkg",
        executable="processor_node",
        name="processor",
        parameters=[{"iterations": iters}],
        output="screen",
    )
    consumer = Node(
        package="default_pkg",
        executable="consumer_node",
        name="consumer",
        output="screen",
    )

    return LaunchDescription(
        [
            DeclareLaunchArgument("rate_hz", default_value="1000.0"),
            DeclareLaunchArgument("payload_size", default_value="1024"),
            DeclareLaunchArgument("iterations", default_value="20"),
            producer,
            processor,
            consumer,
        ]
    )
