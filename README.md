# LCR-ST2 · Miami Nights 2.1.3

[Release 2.1.3](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/tree/v2.1.3) · [Downloads](#downloads) · [User guide](docs/LCR-ST2-Miami-Nights-EN.pdf) · [Russian version](README.ru.md)

[VlasovLab](https://vlasovlab.ru/en/) firmware for **FNIRSI LCR-ST2** smart tweezers with an offline desktop monitor. Version 2.1.3 fixes a USB disconnect triggered by a brief loss of charger status.

> [!WARNING]
> **USB in 2.1.3 is for private testing only.** This build uses the [shared test ID `1209:0001`](https://pid.codes/1209/0001/). Do not manufacture, sell or redistribute devices with this ID.
> VlasovLabTech has [requested a dedicated PID in #1527](https://github.com/pidcodes/pidcodes.github.com/pull/1527). `1209:5A21` is not used in this build.

> [!CAUTION]
> **Disconnect power and fully discharge capacitors before testing components.** USB can affect readings and suppress voltage warnings. Some pulses may go undetected even on battery power. Do not rely on automatic cutoff.

| Main menu | Low inductance |
|:---:|:---:|
| ![Miami Nights main menu](images/menu.png) | ![L mode, 82.3 nH](images/inductance.png) |
| **Diode test** | **Voltage trend** |
| ![D mode, Vf 45 mV, reverse current about 167 µA at 182 mV](images/diode.png) | ![Voltage history with a cursor](images/trend.png) |

These LCD examples illustrate the controls. The number of digits on screen does not establish accuracy.

## Changes in 2.1.3

- **USB.** The meter keeps an active USB stream during a brief loss of charger status if USB frames are fresh and the battery does not report a low charge. The grace period ends 100 ms after the last positive status. Turning USB DATA off still takes effect immediately.
- **Monitor.** When the tips open in LCR or diode mode, the plot stays at the last reading. Select **All** to see earlier contacts. Line breaks mark FN/VL switches and data gaps. Statistics use the bright segments with matching settings.
- **For inductors in the tens or hundreds of nanohenries, start at 1 kHz or 100 kHz.** At 100 Hz, the meter can show microhenries and take seconds to enter VL or miss the transition.
- If one movement triggers two **CONTACT** events, try **MIN TIME → 5 ms**. This may hide short breaks. Measurement algorithms and default settings are unchanged.

## Changes in 2.1.2

Use **CONTACT** to find where a wire breaks or reconnects as it bends. Test unpowered circuits only. In **D**, press **MENU**. Hold the wheel center for setup. On the CONTACT screen, press the center briefly to start and wait for **ARMED**.

- **FIND → BREAK** detects an open circuit or a rise in impedance magnitude. BASE starts at the median of three closed readings and can fall when the connection improves. With RISE → 2X BASE, the threshold is the lower of LIMIT and BASE + max(0.5 Ω, BASE). A 0.1 Ω baseline with LIMIT at 10 Ω gives a 0.6 Ω threshold. RISE → OFF uses LIMIT alone.
- **FIND → RETURN** detects a brief reconnection. Start with an open wire or a reading at or above LIMIT. With LIMIT at 10 Ω, a reading at or below 8 Ω triggers the event. The meter must see LIMIT or OPEN again before another event.
- **10 kHz · INSTANT · ALL** is the starting point for brief events. Each fast U/I pair takes 0.4 ms. You can also select 1 kHz or require confirmation starting at 2 ms. With nonzero volume and ALL ARCADE or ALL SOFT, the meter sounds once per event. A sustained OPEN stays quiet.
- **LAST** shows the interval between detected transitions. GAP indicates interrupted data. The ARM emulator detected abrupt 0.5 ms and 1 ms opens at all 800 starting offsets in a cycle. Results depend on the transition shape and probe contact. The minimum duration on physical hardware has yet to be established.

| Rise from BASE | Brief reconnection |
|:---:|:---:|
| ![BREAK, 0.58 ohm threshold](images/contact-break.png) | ![RETURN, one reconnection](images/contact-return.png) |

Update the monitor along with the firmware for fast CONTACT scope captures.

## Changes in 2.1.1

- When the test current falls short of 1 mA, the meter can estimate forward voltage at 1 mA from several points collected during the same contact. **EST 1 mA** identifies the estimate. **IF** still shows the actual current. A peak of at least 495 µA is required, and the curve must pass quality checks.
- **WAIT** appears in the IF field during adjustment. A **LOW** reading with insufficient current and no projection gets a flashing yellow warning and a color change in IF. Color separates reverse current and reverse voltage. The meter displays them as a pair.
- In **D** mode, a confirmed tap sounds at 3 kHz for at least 36 ms. A sustained contact produces a continuous tone. A new contact can sound immediately. If confirmations stop, the tone expires 90 ms after the last one.
- After half a second of contact, a 20 ms break interrupted the tone in 30 of 30 ARM emulation runs, compared with 0 of 30 for stock 1.5.5. Both missed 10 ms breaks. These are timer outputs.

The [2.1.3 user guide](docs/LCR-ST2-Miami-Nights-EN.pdf) shows how to read **EST 1 mA**, **IF** and **IR** in chapter 5.

## Downloads

| File | Purpose |
| --- | --- |
| [Full package · ZIP](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/archive/refs/heads/main.zip) | Current firmware, source code, desktop monitor, Windows launcher and both updated guides. |
| [ST2V213.BIN](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/tags/v2.1.3/firmware/bin/ST2V213.BIN) | Single application image for the LCR-ST2. Keep the existing bootloader. |
| [ST2-Monitor.html](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/heads/main/monitor/ST2-Monitor.html) | Updated monitor for firmware 2.1.3. Save the file and open it locally. In LCR and diode mode the plot stays at the last reading when the tips open. Select **All** to see earlier contacts under the same settings. The meter and log show the current status. |
| [English guide](docs/LCR-ST2-Miami-Nights-EN.pdf) · [HTML](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/heads/main/docs/ST2-Miami-Nights-Guide-EN.html) | Illustrated instructions, settings and troubleshooting. |
| [Russian guide](docs/LCR-ST2-Miami-Nights-RU.pdf) · [HTML](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/raw/refs/heads/main/docs/ST2-Miami-Nights-Guide.html) | The same instructions in Russian. |
| [SHA256SUMS](SHA256SUMS) | Checksums for the BIN, monitor and guides. |

Save HTML files with the **.html** extension. Keep both guide files in the same folder to switch languages offline. Each contains its own PDF. The optional [Windows launcher](monitor/ST2-Monitor.cmd) goes next to the monitor HTML file.

## Connect the meter

1. Open the monitor in desktop Chrome or Edge. Try the simulated readings before connecting a meter. Press **S** to see a generated 10 Hz sine wave.
2. On compatible firmware turn on **SETTINGS → USB DATA**, open a measurement and release **HOLD**. Connect a USB data cable, choose **Connect USB** and select **LCR-ST2 Miami Nights**. Windows uses the built-in HID driver. Check that the Demo badge changes to USB. The monitor also recognizes the previous **VlasovLab ST2** device name.
3. Start recording, press **M** to mark an event and export the session as CSV. Save scope frames separately in Scope. Use **F1** for shortcuts.

Chapters 14–16 of the [guide](docs/LCR-ST2-Miami-Nights-EN.pdf) show how to select channels, compare two points with cursors, record a session and replay it.

## Installing 2.1.3

Our LCR-ST2 shipped with firmware 1.4.0 and ran both 1.5.5 and our firmware. We do not know whether multiple hardware revisions exist or how to identify them. The firmware version alone cannot establish compatibility.

> [!CAUTION]
> **Install at your own risk.** We left the original bootloader intact and successfully restored the stock firmware on our unit. We cannot guarantee installation, correct operation or recovery on another meter.

We reproduced the 2.1.3 binary from source. Hardware checks used UP01. Only two bytes changed for release, one in the displayed version and one in the USB revision. In a reverse-polarity test with USB connected, we observed a missed warning. The test did not reach the cutoff threshold. See [limits](#limits) before flashing.

**RESET** clears USER calibration. FACTORY, WORKING and built-in corrections are preserved. **CAL TX** exports FACTORY and WORKING only.

Check the model and have a compatible recovery image from [FNIRSI](https://www.fnirsi.com/pages/manuals-firmwares?category=component-testing) available. Charge the meter and disconnect the tips. Compare the downloaded BIN with [its SHA-256](firmware/bin/ST2V213.sha256), for example with `Get-FileHash .\ST2V213.BIN -Algorithm SHA256` in PowerShell.

Switch off and unplug the meter. Hold the wheel center and press power. When the update screen appears, release both buttons and connect to a Windows PC. Copy **only ST2V213.BIN** to the root of **IAP**. Do not format the drive or unplug during writing. After restart check **SETTINGS → ABOUT**, review calibration and test a familiar part. For rollback use the same procedure with a compatible original image. See chapter 1 of the guide.

## On the meter

- **L** at **1 kHz or 100 kHz** with **L METHOD → VLASOVLAB** automatically selects the 100 kHz, 0.6 V profile for small inductors. The VL indicator identifies it. Keep the contact points fixed. Repeat after releasing the part.
- **SPEED** offers FAST, ADAPTIVE and PRECISION. Both slower modes acquire a new part quickly. PRECISION then smooths more strongly and follows small changes more slowly.
- **D** shows polarity, forward voltage and actual current. Compare diodes at the same current. This mode also provides audible continuity testing.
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

The [firmware builder](firmware/build.py) compares independent builds and writes `firmware/build/ST2V213.BIN`. Compare its hash with [the bundled image](firmware/bin/ST2V213.sha256). For an assigned ID, use `python firmware/build.py --public --usb-id VVVV:PPPP` with actual hexadecimal values. The [monitor builder](monitor/src/build.py) bundles the assets, fonts and scripts into a single HTML file. Neither build writes to the meter.

[Report an issue](https://github.com/VlasovLabTech/LCR-ST2-Miami-Nights/issues) with your firmware version, relevant settings and steps to reproduce. Keep personal information out of public reports.

## License

The firmware and desktop monitor are available under the [MIT License](LICENSE). Third-party fonts retain their own licenses. See [monitor/src/fonts](monitor/src/fonts) for the notices included in the bundled files.

The [test USB ID 1209:0001](https://pid.codes/1209/0001/) is shared and reserved for private testing. The software license does not grant rights to that identifier.
