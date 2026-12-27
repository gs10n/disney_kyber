# Disney Kyber

Install the FAP in /ext/apps/RFID on a Flipper Zero running
[gs10n's em4305 firmware](https://github.com/gs10n/flipperzero-firmware/tree/8cbca0c8aafc2f875fd1efa410695280029a9c6c).
The app requires the exported em4305_read_capture function.

Launch to scan and hold the crystal against the LF antenna. The app retries until
a valid register 9 reply arrives. Press OK to rescan or Back to exit. Back stops
retries immediately. The active capture can take about two seconds to finish.
The reader never writes to a tag.

Names use the Series 2 Voice and Address 9 columns of the Kyber Crystals (Series 2)
tab in [Galaxy's Edge Research](https://docs.google.com/spreadsheets/d/13P_GE6tNYpGvoVUTEQvA3SQzMqpZ-SoiWaTNoJoTV9Q/edit).
A valid unlisted word displays Unknown crystal and its hex value.
Series 1 identification would require other tag data.

## Build and test

Place this directory in applications_user/disney_kyber in the firmware tree.
From the firmware root run `./fbt fap_disney_kyber`.

For synthetic RF/32 bi-phase and RF/64 Manchester tests, run from the app directory
with FW pointing to the firmware root.

```sh
cc -I. -I"$FW/lib" kyber.c tests/decoder.c -o /tmp/test_kyber
/tmp/test_kyber
```

On hardware, start without a crystal and wait through several retries. Present a
known crystal and compare the result with a separate CLI read using
`rfid em4305_read 9`. Rescan with a second crystal, then rescan without a tag
and press Back to verify cancellation.
