# LCR-ST2 · Miami Nights 2.1

[Release 2.1](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/releases/tag/v2.1) · [Downloads](#downloads) · [User guide](docs/LCR-ST2-Miami-Nights-EN.pdf) · [Russian version](README.ru.md)

[VlasovLab](https://vlasovlab.ru/en/) firmware for the **FNIRSI LCR-ST2** smart tweezers with an offline desktop monitor. Miami Nights 2.1 stabilizes low-inductance readings, extends the diode test range and plots voltage over time on the meter. Connect via USB to record measurements and export CSV files.

> [!WARNING]
> **USB in 2.1 is for private testing only.** This build uses the [shared test ID `1209:0001`](https://pid.codes/1209/0001/). Do not manufacture, sell or redistribute devices with this ID.
> VlasovLabTech has [requested a dedicated PID in #1527](https://github.com/pidcodes/pidcodes.github.com/pull/1527). At release time, `1209:5A21` is pending and is not used in this build.

> [!CAUTION]
> **Disconnect power and fully discharge capacitors before testing components.** USB can affect readings and suppress voltage warnings. Some pulses may go undetected even on battery power. Do not rely on automatic cutoff.

| Main menu | Low inductance |
|:---:|:---:|
| ![Miami Nights main menu](images/menu.png) | ![L mode, 82.3 nH](images/inductance.png) |
| **Diode test** | **Voltage trend** |
| ![D mode, 120 mV at 1 mA](images/diode.png) | ![Voltage history with a cursor](images/trend.png) |

These LCD examples illustrate the controls. The number of digits on screen does not establish accuracy.

## Downloads

| File | Purpose |
| --- | --- |
| [Full package · ZIP](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/releases/download/v2.1/LCR-ST2-Miami-Nights-2.1.zip) | Firmware, source code, desktop monitor, Windows launcher and both guides. |
| [ST2V21.BIN](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/releases/download/v2.1/ST2V21.BIN) | Single application image for the LCR-ST2. Keep the existing bootloader. |
| [ST2-Monitor.html](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/releases/download/v2.1/ST2-Monitor.html) | Download and open locally. Includes Monitor and Scope, English and Russian. |
| [English guide](docs/LCR-ST2-Miami-Nights-EN.pdf) · [HTML](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/releases/download/v2.1/ST2-Miami-Nights-Guide-EN.html) | Illustrated instructions, settings and troubleshooting. |
| [Russian guide](docs/LCR-ST2-Miami-Nights-RU.pdf) · [HTML](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/releases/download/v2.1/ST2-Miami-Nights-Guide.html) | The same instructions in Russian. |
| [SHA256SUMS](SHA256SUMS) | Checksums for the BIN, monitor and guides. |

Save HTML files with the **.html** extension. Keep both guide files in the same folder to switch languages offline. Each contains its own PDF. The optional [Windows launcher](monitor/ST2-Monitor.cmd) goes next to the monitor HTML file.

## Connect the meter

1. Open the monitor in desktop Chrome or Edge. Try the simulated readings before connecting a meter. Press **S** to see a generated 10 Hz sine wave.
2. On compatible firmware turn on **SETTINGS → USB DATA**, open a measurement and release **HOLD**. Connect a USB data cable, choose **Connect USB** and select **LCR-ST2 Miami Nights**. Windows uses the built-in HID driver. Check that the Demo badge changes to USB. The monitor also recognizes the previous **VlasovLab ST2** device name.
3. Start recording, press **M** to mark an event and export the session as CSV. Save scope frames separately in Scope. Use **F1** for shortcuts.

Chapters 13–15 of the [guide](docs/LCR-ST2-Miami-Nights-EN.pdf) show how to select channels, compare two points with cursors, record a session and replay it.

## Installing 2.1

Our LCR-ST2 shipped with firmware 1.4.0 and ran both 1.5.5 and our firmware. We do not know whether multiple hardware revisions exist or how to identify them. The firmware version alone cannot establish compatibility.

> [!CAUTION]
> **Install at your own risk.** We left the original bootloader intact and successfully restored the stock firmware on our unit. We cannot guarantee installation, correct operation or recovery on another meter.

We reproduced the BIN from the published source and tested the 2.1 image in emulation. Hardware checks covered the preceding RC3. In a reverse-polarity test with USB connected, we observed a missed warning. The test did not reach the cutoff threshold. See [limits](#limits) before flashing.

**RESET** clears USER calibration. FACTORY, WORKING and built-in corrections are preserved. **CAL TX** exports FACTORY and WORKING only.

Check the model and have a compatible recovery image from [FNIRSI](https://www.fnirsi.com/pages/manuals-firmwares?category=component-testing) available. Charge the meter and disconnect the tips. Compare the downloaded BIN with [its SHA-256](firmware/bin/ST2V21.sha256), for example with `Get-FileHash .\ST2V21.BIN -Algorithm SHA256` in PowerShell.

Switch off and unplug the meter. Hold the wheel center and press power. When the update screen appears, release both buttons and connect to a Windows PC. Copy **only ST2V21.BIN** to the root of **IAP**. Do not format the drive or unplug during writing. After restart check **SETTINGS → ABOUT**, review calibration and test a familiar part. For rollback use the same procedure with a compatible original image. See chapter 1 of the guide.

## On the meter

- **L** with **L METHOD → VLASOVLAB** automatically selects the 100 kHz, 0.6 V profile for small inductors. The VL indicator identifies it. Keep the contact points fixed. Repeat after releasing the part.
- **SPEED** offers FAST, ADAPTIVE and PRECISION. Both slower modes acquire a new part quickly. PRECISION then smooths more strongly and follows small changes more slowly.
- **D** shows polarity, forward voltage and test current. Compare diodes at the same current. CONTACT can catch intermittent connections.
- **VOLTAGE** offers a meter, TREND with a cursor and automatic hold, WATCH for threshold crossings, TIMER and experimental SCOPE. SWEEP and SORTING are available in the main menu.

## Limits

- Disconnect power and fully discharge capacitors before testing components. **EXT VOLT GUARD** can stop excitation in AUTO, R, L and C. A red **!** with a DC or RMS reading warns of external voltage. If the **EXT VOLTAGE** screen appears, remove the tips and press **MENU**. The tips stay electrically connected until you remove them.
- For voltage measurements only, respect the **±30 V** input limit including peaks. Never probe mains. See the [meter manual](https://storage.eleshop.eu/files/FnirsiLCR-ST2usermanual.pdf). USB can change high-resistance and small-capacitance readings. Repeat without the cable.
- **SCOPE is experimental.** In our tests, the meter distorted the generator waveform at some frequencies. Use it for a rough estimate of shape, frequency and amplitude. The 10 Hz demo is simulated. A sampling rate of up to 4 million samples per second does not establish input bandwidth. For precise measurements, use an oscilloscope.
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
