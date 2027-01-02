# Speaker equalizer

All three devices have an equalizer for the speaker. Use it to adapt the sound to your speaker and your enclosure.

The equalizer operates in the audio chip (DAC), so it uses no processing time of the ESP32. It changes all sounds of the
device: music, responses, and alarms. It is off by default.

## Settings

The settings are on the device page in Home Assistant, in the configuration section. A change applies immediately. The
device keeps the settings after a restart.

| Setting | Range | Function |
| --- | --- | --- |
| `Speaker EQ` | on, off | Turns all filters on or off. |
| `Speaker EQ high-pass` | 0 to 300 Hz | Removes the bass below this frequency. `0` turns this filter off. |
| `Speaker EQ band 1 frequency`, `Speaker EQ band 2 frequency` | 100 to 16000 Hz (XVF3800: 300 to 16000 Hz) | The center of the cut. |
| `Speaker EQ band 1 gain`, `Speaker EQ band 2 gain` | -18 to 0 dB | The depth of the cut. `0` turns this band off. |
| `Speaker EQ band 1 Q`, `Speaker EQ band 2 Q` | 0.5 to 10 | The width of the cut. A higher value makes the cut narrower. |

The equalizer cannot make a frequency louder. To make a weak range more audible, cut the strong ranges. Then increase the
volume.

The audio chip of the Respeaker XVF3800 is different:

- The high-pass is less steep, so more bass stays below the set frequency.
- A narrow and deep cut below 500 Hz is less accurate.
- The filters are off for a moment when you change a setting.
- The equalizer also changes the sound of the line out.

## Tune the speaker

Before you start, close all gaps in the enclosure. A change to the enclosure changes the sound, so you must then tune
the speaker again.

1. Install a spectrum analyzer app on your phone.
2. Turn `Speaker EQ` off.
3. Put the phone about 30 cm from the device.
4. Play pink noise on the device at your usual volume.
5. Write down the frequencies of the two highest peaks.
6. Turn `Speaker EQ` on.
7. Set `Speaker EQ high-pass` to the frequency where the bass starts to fall. For a small speaker, start with 120 Hz.
8. Set the frequency of band 1 to the highest peak.
9. Decrease the gain of band 1 until the peak is level with the frequencies around it.
10. Do steps 8 and 9 again for band 2 and the second peak.
11. Play music that you know.
12. Turn `Speaker EQ` off and on to compare the sound.

Do not move the phone between measurements. A phone microphone is not accurate below about 100 Hz.

A deep and narrow dip in the curve is frequently a reflection in the room. Do not try to correct it.
