"""Compile the ESP32-S3 low-level camera driver.

The upstream esp32-camera library manifest only selects ``driver``,
``conversions`` and ``sensors``. Its ESP-IDF CMakeLists also compiles
``target/esp32s3/ll_cam.c``; without that source, a PlatformIO Arduino build
links with undefined ``ll_cam_*`` symbols referenced by ``driver/esp_camera.c``.
"""

import os

Import("env")


def find_camera_library():
    """Return the installed esp32-camera library directory, if present."""
    library_root = env.subst("$PROJECT_LIBDEPS_DIR")
    environment_name = env.subst("$PIOENV")
    for directory_name in ("esp32-camera", "esp32-camera.git"):
        candidate = os.path.join(library_root, environment_name, directory_name)
        if os.path.isdir(candidate):
            return candidate
    return None


camera_directory = find_camera_library()
if camera_directory is None:
    print("esp32-camera: library directory not found; target driver skipped")
else:
    target_directory = os.path.join(camera_directory, "target")
    low_level_source = os.path.join(target_directory, "esp32s3", "ll_cam.c")
    if not os.path.isfile(low_level_source):
        print("esp32-camera: target/esp32s3/ll_cam.c not found")
    else:
        env.Append(
            CPPPATH=[
                os.path.join(camera_directory, "driver", "include"),
                os.path.join(camera_directory, "driver", "private_include"),
                os.path.join(camera_directory, "conversions", "include"),
                os.path.join(camera_directory, "sensors", "private_include"),
                os.path.join(camera_directory, "target", "private_include"),
                os.path.join(camera_directory, "target", "jpeg_include"),
            ]
        )
        env.BuildSources(
            os.path.join(env.subst("$BUILD_DIR"), "esp32-camera-target"),
            target_directory,
            src_filter=["-<*>", "+<esp32s3/ll_cam.c>"],
        )
