"""Keep local machine paths out of CrossPad firmware diagnostics."""
Import("env")  # PlatformIO provides the active SCons environment

framework = env.PioPlatform().get_package_dir("framework-arduinoespressif32")
if framework:
    env.Append(CCFLAGS=[f"-ffile-prefix-map={framework}=arduino-esp32"])
