# Redmi 15C 5G (Tornado) • Linux 7.3.6

Experimental ARM64 bring-up. Do not flash these artifacts. Boot, RAM reservations and peripherals have yet to be verified on Tornado. The DT uses the stock 1 GiB placeholder and requires bootloader memory and reservation fixups. UART0 is selected for early testing. Internal UFS remains disabled pending power-domain support. Display panels, touch, PMIC, charging, radio, Wi-Fi, Bluetooth, cameras, audio, sensors and GPU need further porting or validation.

Pushes to the Tornado branch run GitHub Actions. The workflow verifies a pinned kernel.org source archive, applies the files in overlay, integrates MT6835 clocks and pin control into Kbuild, and builds the kernel and separate board DTB. It rejects module selections and .ko output. The artifact includes Image, Image.gz, the DTB, kernel.config, System.map and SHA256SUMS. A successful run verifies compilation only. No Android boot image or initramfs is supplied.

## Sources

* Linux 7.3.6 from kernel.org. The Xaga reference forces an embedded MT6895 DTB and performs board-specific register writes, so this branch uses a clean upstream base.
* heppysingh/linux at 75de95d6a0b690d4470ed7318b3afd1baf219d15 for MT6835 clocks, pinctrl, thermal IDs and device trees, adapted to 7.3.
* Xiaomi_Kernel_OpenSource at 0aad0149a0dc51812858eecd18a8acdc7706a331 for MT6835 bindings and Tornado hardware reference.
