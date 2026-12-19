"""AOSP 13 ARM64 revision 2 and its software-emulation profile for Linux x86_64."""
from pathlib import Path

ANDROID = Path('system-images/android-33/default/arm64-v8a')
ENGINE = Path('emulator/qemu/linux-x86_64/qemu-system-aarch64')
BASE_SHA = 'a2a5eccce9411da7a286c86f38d9cc2c9a071c8c52c6f350e0811a48975b591a'
# 512-byte sectors relative to the SDK super partition.
SOURCE = dict(system_ext=(1638400,285816),product=(1925120,565800),vendor=(2492416,177408))


def configure(emulator, env, headless):
    # The SDK launcher on x86_64 only selects native guests. Its separate
    # aarch64 engine supports TCG. The virt board provides PCI for input/audio.
    emulator[0] = '/sdk/'+str(ENGINE)+('-headless' if headless else '')
    emulator += ['-accel','off','-no-sim','-feature','-BluetoothEmulation,-VirtioWifi,-ModemSimulator',
                 '-qemu','-machine','virt','-accel','tcg,thread=multi']
    env.update(LD_LIBRARY_PATH='/sdk/emulator/lib64:/sdk/emulator/lib64/qt/lib:'
                               '/sdk/emulator/lib64/gles_swiftshader:/sdk/emulator/lib64/vulkan',
               QT_PLUGIN_PATH='/sdk/emulator/lib64/qt/plugins',
               ANDROID_EMULATOR_LAUNCHER_DIR='/sdk/emulator')
