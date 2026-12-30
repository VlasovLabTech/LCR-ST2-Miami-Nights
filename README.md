# LCR-ST2 · Miami Nights

> [!WARNING]
> **USB in 2.1 is for private testing only.** This build uses the [shared test ID `1209:0001`](https://pid.codes/1209/0001/). Do not manufacture, sell or redistribute devices with this ID.
> VlasovLabTech has [requested a dedicated PID in #1527](https://github.com/pidcodes/pidcodes.github.com/pull/1527). At release time, `1209:5A21` is pending and is not used in this build.

[На русском](README.ru.md) · [VlasovLab](https://vlasovlab.ru/en/) · [User guide](docs/LCR-ST2-Miami-Nights-EN.pdf)

Alternative firmware for the **FNIRSI LCR-ST2** measuring tweezers and an offline USB monitor for the desktop. We worked on steadier readings at low inductance, extended the diode test range and added a voltage history you can read right on the meter.

> **Testing for 2.1.** The binary rebuilds from source. Hardware checks covered the preceding RC3. The final image with its new USB name was checked in emulation. Read the [limits](#limits) before flashing.
>
> **USB and external voltage.** With USB connected to a computer, readings can be distorted. EXT VOLT GUARD missed a warning during a reverse-polarity test. The cutoff itself was not tested in that case. Do not rely on automatic cutoff. Disconnect power and fully discharge capacitors before testing components.

Windows uses its built-in HID driver. Use this release of the monitor and select **LCR-ST2 Miami Nights**. The monitor also recognizes the earlier **VlasovLab ST2** name. Some pulsed signals may go undetected even on battery power. RESET keeps FACTORY, WORKING and built-in corrections but clears USER. CAL TX in Calibration exports FACTORY and WORKING only.

| Main menu | Low inductance |
|:---:|:---:|
| ![Miami Nights main menu](images/menu.png) | ![L mode, 82.3 nH](images/inductance.png) |
| **Diode test** | **Voltage trend** |
| ![D mode, 120 mV at 1 mA](images/diode.png) | ![Voltage history with a cursor](images/trend.png) |

These LCD examples illustrate the controls. The number of digits on screen does not establish accuracy.

## Downloads

| File | Purpose |
| --- | --- |
| [ST2V21.BIN](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/heads/main/firmware/bin/ST2V21.BIN) | Single application image for the LCR-ST2. Keep the existing bootloader. |
| [ST2-Monitor.html](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/heads/main/monitor/ST2-Monitor.html) | Download and open locally. Includes Monitor and Scope, English and Russian. |
| [English guide](docs/LCR-ST2-Miami-Nights-EN.pdf) · [HTML](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/heads/main/docs/ST2-Miami-Nights-Guide-EN.html) | Illustrated instructions, settings and troubleshooting. |
| [Русская инструкция](docs/LCR-ST2-Miami-Nights-RU.pdf) · [HTML](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/heads/main/docs/ST2-Miami-Nights-Guide.html) | Руководство пользователя на русском. |
| [SHA256SUMS](SHA256SUMS) | Checksums for the BIN, monitor and guides. |

Save HTML files with the **.html** extension. Keep both guide files in the same folder to switch languages offline. Each contains its own PDF. The optional [Windows launcher](monitor/ST2-Monitor.cmd) goes next to the monitor HTML file.

## Try it on your desk

1. Open the monitor in desktop Chrome or Edge. Try the simulated readings before connecting a meter. Press **S** to see a generated 10 Hz sine wave.
2. On compatible firmware turn on **SETTINGS → USB DATA**, open a measurement and release **HOLD**. Connect a USB data cable, choose **Connect USB** and select **LCR-ST2 Miami Nights**. Check that the Demo badge changes to USB.
3. Start recording, press **M** to mark an event and export the session as CSV. Save scope frames separately in Scope. Use **F1** for shortcuts.

## Installing 2.1

Check the model and have a compatible recovery image from [FNIRSI](https://www.fnirsi.com/pages/manuals-firmwares?category=component-testing) available. Charge the meter and disconnect the tips. Compare the downloaded BIN with [its SHA-256](firmware/bin/ST2V21.sha256), for example with `Get-FileHash .\ST2V21.BIN -Algorithm SHA256` in PowerShell.

Switch off and unplug the meter. Hold the wheel center and press power. When the update screen appears, release both buttons and connect to a Windows PC. Copy **only ST2V21.BIN** to the root of **IAP**. Do not format the drive or unplug during writing. After restart check **SETTINGS → ABOUT**, review calibration and test a familiar part. For rollback use the same procedure with a compatible original image. See chapter 2 of the guide.

## On the meter

- **L** with **L METHOD → VLASOVLAB** automatically selects the 100 kHz, 0.6 V profile for small inductors. The VL indicator identifies it. Keep the contact points fixed. Repeat after releasing the part.
- **SPEED** offers FAST, ADAPTIVE and PRECISION. Both slower modes acquire a new part quickly. PRECISION then smooths more strongly and follows small changes more slowly.
- **D** shows polarity, forward voltage and test current. Compare diodes at the same current. CONTACT can catch intermittent connections.
- **VOLTAGE** offers a meter, TREND with a cursor and automatic hold, WATCH for threshold crossings, TIMER and experimental SCOPE. SWEEP and SORTING are available in the main menu.

## Limits

- Disconnect power and fully discharge capacitors before testing components. **EXT VOLT GUARD** can stop excitation in AUTO, R, L and C. The tips remain connected. If warned, remove the tips, check for external voltage and return with MENU.
- For voltage measurements only, respect the **±30 V** input limit including peaks. Never probe mains. See the [meter manual](https://storage.eleshop.eu/files/FnirsiLCR-ST2usermanual.pdf). USB can change high-resistance and small-capacitance readings. Repeat without the cable.
- **SCOPE is experimental.** The waveform may be distorted. Up to 4 million samples per second describes sampling speed. Input bandwidth is unverified. Check critical signals with a separate oscilloscope.
- This build uses the [shared test USB identifier 1209:0001](https://pid.codes/1209/0001/). Do not manufacture, sell or redistribute devices with this ID. For deployment use an assigned VID/PID in the firmware and in `hidFilter` in [app.js](monitor/src/app.js), then rebuild both.

## Build from source

Use Python 3.10+ and GNU Arm Embedded tools on PATH, including newlib-nano. The bundled image was built with GNU Tools for STM32 14.3.rel1.20251027-0700, GCC 14.3.1. From the repository root run

```sh
python firmware/build.py --repeat
python monitor/src/build.py
```

The [firmware builder](firmware/build.py) compares independent builds and writes `firmware/build/ST2V21.BIN`. Compare its hash with [the bundled image](firmware/bin/ST2V21.sha256). For an assigned ID, use `python firmware/build.py --public --usb-id VVVV:PPPP` with actual hexadecimal values. The [monitor builder](monitor/src/build.py) bundles the assets, fonts and scripts into a single HTML file. Neither build writes to the meter.

[Report an issue](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/issues) with your firmware version, relevant settings and steps to reproduce. Keep personal information out of public reports.

## License

The firmware and desktop monitor are available under the [MIT License](LICENSE). Third-party fonts retain their own licenses. See [monitor/src/fonts](monitor/src/fonts) for the notices included in the bundled files.

The [test USB ID 1209:0001](https://pid.codes/1209/0001/) is shared and reserved for private testing. The software license does not grant rights to that identifier.
