# Move Experience

Move Experience 3.1.3 applies the reference design across the daily watch screens. It builds on the HealthyPi 3.1 application, including upstream V1 and V2 display detection, sensor drivers, storage format and bootloader.

## On the watch

- Hold the clock face or select **Settings → Display → Watch face**. Swipe through eight previews or use the arrow buttons. Tap **Use face** to apply a choice.
- Swipe down to open **Controls**. The three shortcuts open Device, Always-on and Settings. The Bluetooth ring reflects the live connection. The horizontal brightness slider previews while dragging and saves when released.
- Open **Settings** to reach Display, Profile and Device. Under **Display → Always-on**, choose Digital, Analog, Status or Match and set the sleep brightness. Status shows time, date and battery. Match uses a compact version of the active face's clock design. Tap the screen or use the crown to wake the watch.
- Swipe up from the clock to open **Metrics**. Open **Trends** for heart rate, skin temperature or HRV. The activity and vitals pages show steps and blood oxygen. **Spot checks** lets you select ECG, SpO₂ or EDA before starting. **BP trend** is also available in Metrics.
- Trend lines use cached readings from the watch. The charts leave gaps where samples are missing. ECG shows a live trace during capture and reports whether the recording was saved.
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

The branch builds using nRF Connect SDK 3.4.0 and board `healthypi_move/nrf5340/cpuapp`. Use the firmware manifest and standard sysbuild invocation from the repository. The tested Windows build generated an 824,872-byte signed app image, within the 868,352-byte OTA slot. MCUboot signature verification passed. The new display type and icons use subsets of the bundled Inter and Material Symbols sources.

For a watch already on Move Experience 3.1.2, `Move-Experience-3.1.3-app-only.zip` holds image 0 and its Nordic manifest. In the phone app open **Device → Firmware update → Advanced options → Select firmware file (.zip)**. The bootloader replaces the application in place. The bench unit's original factory 3.1.0 app hash differed from the public 3.1.0 release.

[Official firmware release files](https://github.com/Protocentral/healthypi-move-fw/releases/tag/v3.1.0)

## Bench acceptance

The native LVGL renderer produced all eight faces, four AOD layouts, Controls, the face picker, the main Settings pages, trend charts and both ECG recording states with sample data. The signed 3.1.3 app was installed over Bluetooth. After reboot, the watch reported 3.1.3+0 and MCUboot reported the expected image active, confirmed and bootable. Encrypted writes and readbacks passed for Split, Stride and Meridian, and the original Digital selection was restored.

Confirm touch on the installed build, all eight faces at 12- and 24-hour settings, all measurement entries and an end-to-end iPhone face change. Let each AOD style sleep past a minute boundary, then confirm brightness and touch/crown wake. Record swipe response and battery drain on the watch before making performance claims.
