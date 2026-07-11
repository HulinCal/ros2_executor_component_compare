cmake_minimum_required(VERSION 3.8)
project(optimized_pkg)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic -O2)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_lifecycle REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(std_msgs REQUIRED)
find_package(lifecycle_msgs REQUIRED)

# ---------- Producer component ----------
add_library(producer_component SHARED src/producer_component.cpp)
target_compile_definitions(producer_component PRIVATE "COMPOSITION_BUILDING_DLL")
ament_target_dependencies(producer_component
  rclcpp rclcpp_lifecycle rclcpp_components std_msgs lifecycle_msgs)
rclcpp_components_register_node(producer_component
  PLUGIN "optimized_pkg::ProducerLifecycle"
  EXECUTABLE producer_node)
install(TARGETS producer_component
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin)

# ---------- Processor component ----------
add_library(processor_component SHARED src/processor_component.cpp)
target_compile_definitions(processor_component PRIVATE "COMPOSITION_BUILDING_DLL")
ament_target_dependencies(processor_component
  rclcpp rclcpp_lifecycle rclcpp_components std_msgs lifecycle_msgs)
rclcpp_components_register_node(processor_component
  PLUGIN "optimized_pkg::ProcessorLifecycle"
  EXECUTABLE processor_node)
install(TARGETS processor_component
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin)

# ---------- Consumer component ----------
add_library(consumer_component SHARED src/consumer_component.cpp)
target_compile_definitions(consumer_component PRIVATE "COMPOSITION_BUILDING_DLL")
ament_target_dependencies(consumer_component
  rclcpp rclcpp_lifecycle rclcpp_components std_msgs lifecycle_msgs)
rclcpp_components_register_node(consumer_component
  PLUGIN "optimized_pkg::ConsumerLifecycle"
  EXECUTABLE consumer_node)
install(TARGETS consumer_component
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin)

install(DIRECTORY launch
  DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
