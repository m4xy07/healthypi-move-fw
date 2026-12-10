# Move Experience

Move Experience 3.1.1 builds on the 3.1.0 HealthyPi application, including the upstream V1 and V2 display detection. The sensor drivers, history format, MCUboot layout, app-core-to-radio interface and sensor algorithms come from the existing firmware.

## On the watch

- Hold the clock face or open **Settings → Watch face**. Digital, Minimal, Orbit, Split, Pulse, Stride, Vitals and Meridian are selectable. Digital and Minimal retain their earlier saved IDs.
- Tap **Metrics** or swipe up from the clock. The launcher opens any of the eight measurement screens directly. Horizontal swipes still step between measurements.
- Open **Settings → Always-on** to enable the sleep display. Choose **AOD face** for Clock, Analog, Status or Match. Status shows time, date and battery. Match uses a compact version of the active face's clock design. **AOD level** selects Dim or Low. Tap or use the crown to return to the active face.
- The sleep display redraws on the minute and shifts position every ten minutes. It uses the panel's existing hardware AOD path with the existing software dim fallback. Battery-life and display-retention effects require physical measurements.

## Hardware and connectivity

The nRF5340 runs the application and the BLE radio on separate cores. The watch uses a 390 × 390 round SH8601 AMOLED. Upstream selects the display initialization and touch driver by detecting the touch controller. Motion and steps come from the BMI323. The watch firmware has paths for wrist optical pulse data, skin temperature, ECG and impedance-based EDA. The finger accessory supplies the separate optical channel for the supported spot checks and BP trend workflow. Existing health algorithms and estimation limits still apply.

The parts list and firmware expose BLE and a motion sensor. GPS fixes, Wi-Fi, audio and haptic effects would require additional hardware. This version uses the fitted hardware for better access to measurements and for the always-on display. It retains the existing BLE Healthy Store sync, live streams and update transport.

Direct USB-C supplied power during the Windows bench check. Windows exposed no COM port, consistent with USB CDC being disabled in the firmware configuration. The included USB/SWD adapter routes SWD signals through the watch connector. Hardware recovery requires a separate probe such as a Nordic nRF5340 DK used as a debugger, or a compatible J-Link, plus the appropriate cable.

[Hardware and sensors](https://protocentral.com/product/healthypi-move/docs/hardware-overview/) · [Sensor details](https://protocentral.com/product/healthypi-move/docs/know-your-sensors/) · [Debug wiring](https://protocentral.com/product/healthypi-move/docs/flashing-debugging/)

## Companion app

The **Device → Watch faces** gallery uses these GATT identifiers on an encrypted BLE link.

| Item | Value |
| --- | --- |
| Service | `b13d0031-9418-4f2e-9055-16347895da21` |
| Characteristic | `b13d0032-9418-4f2e-9055-16347895da21` |
| Read | One byte with the selected face ID |
| Write with response | One byte. IDs 0–7 map to Digital, Minimal, Orbit, Split, Pulse, Stride, Vitals and Meridian, in that order |

The firmware acknowledges the write after saving it. The app reads it back before marking the face as applied. The watch owns the preference and accepts changes from its settings as well. AOD settings are on the watch.

## Build and install

The branch builds using nRF Connect SDK 3.4.0 and board `healthypi_move/nrf5340/cpuapp`. Use the firmware manifest and standard sysbuild invocation from the repository. The tested Windows build generated a 784,476-byte signed app image, within the 868,352-byte OTA slot, and MCUboot signature verification passed.

For a watch already on 3.1.0, `Move-Experience-3.1.1-app-only.zip` holds image 0 and its Nordic manifest. In the phone app open **Device → Firmware update → Advanced options → Select firmware file (.zip)**. The stock bootloader replaces the application in place. The assembled Windows unit reported a different stock app hash from the public 3.1.0 release despite reporting the same version. Treat the official image as a fallback build and confirm hardware recovery before relying on it.

[Official firmware release files](https://github.com/Protocentral/healthypi-move-fw/releases/tag/v3.1.0)

## Bench acceptance

Windows installation transferred the verified signed app over Bluetooth and restarted the watch. MCUboot reported the expected 3.1.1 image active, confirmed and bootable. The watch advertised the new watch-face service and passed encrypted write/readback for Orbit, Meridian and Pulse. Orbit persisted across a reboot. The original Digital face was restored.

Confirm touch on the installed build, all eight faces at 12- and 24-hour settings, all measurement entries and an end-to-end iPhone face change. Let each AOD style sleep past a minute boundary, then confirm brightness and touch/crown wake. Record swipe response and battery drain on the watch before making performance claims.
