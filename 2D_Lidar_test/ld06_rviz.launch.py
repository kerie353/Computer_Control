from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    rviz_config = Path(get_package_share_directory('ldlidar_stl_ros2')) / 'rviz2' / 'ldlidar.rviz'

    return LaunchDescription([
        DeclareLaunchArgument('port', default_value='/dev/ttyUSB0'),
        DeclareLaunchArgument('rviz', default_value='true', choices=['true', 'false']),
        DeclareLaunchArgument('counterclockwise', default_value='true', choices=['true', 'false']),
        Node(
            package='ldlidar_stl_ros2',
            executable='ldlidar_stl_ros2_node',
            name='ld06',
            output='screen',
            parameters=[{
                'product_name': 'LDLiDAR_LD06',
                'topic_name': 'scan',
                'frame_id': 'base_laser',
                'port_name': LaunchConfiguration('port'),
                'port_baudrate': 230400,
                'laser_scan_dir': ParameterValue(LaunchConfiguration('counterclockwise'), value_type=bool),
                'enable_angle_crop_func': False,
            }],
        ),
        Node(
            package='tf2_ros',
            executable='static_transform_publisher',
            name='ld06_static_tf',
            arguments=['--frame-id', 'base_link', '--child-frame-id', 'base_laser'],
        ),
        Node(
            package='rviz2',
            executable='rviz2',
            name='ld06_rviz',
            condition=IfCondition(LaunchConfiguration('rviz')),
            arguments=['-d', str(rviz_config)],
            output='screen',
        ),
    ])
