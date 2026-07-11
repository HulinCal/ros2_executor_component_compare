cmake_minimum_required(VERSION 3.8)
project(default_pkg)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic -O2)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

# Each stage is its own executable -> its own process, default executor.
add_executable(producer_node src/producer_node.cpp)
target_link_libraries(producer_node)
ament_target_dependencies(producer_node rclcpp std_msgs)
install(TARGETS producer_node DESTINATION lib/${PROJECT_NAME})

add_executable(processor_node src/processor_node.cpp)
ament_target_dependencies(processor_node rclcpp std_msgs)
install(TARGETS processor_node DESTINATION lib/${PROJECT_NAME})

add_executable(consumer_node src/consumer_node.cpp)
ament_target_dependencies(consumer_node rclcpp std_msgs)
install(TARGETS consumer_node DESTINATION lib/${PROJECT_NAME})

install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
