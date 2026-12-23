# Pico 2 W with Bluetooth controller input

Uses a Bluetooth controller (through Bluepad32) as the input of GP2040-CE. Defaults to PS4 mode with key authentication.

- Build: `GP2040_BOARDCONFIG=Pico2W cmake -B build && cmake --build build`
- Pair: power the board, put the controller in pairing mode. The board LED turns on when connected.
- Change mode: hold Share + Options + a face button for 3 seconds. Triangle PS4, Circle XInput, Square PS3, Cross Switch. The controller must reconnect after the restart.
- Light bar before the console sets it: white PS4, green XInput, purple PS3, red Switch.
- Web config: hold Start + Square + Triangle for 4 seconds, or connect GPIO 17 to GND while plugging in.
- Web config over Wi-Fi: see below.
- GPIO 23, 24, 25 and 29 belong to the radio. Do not map them.
- USB host add-ons have not been tested together with Bluetooth.
- BTstack and cyw43-driver restrict commercial use; see the [third-party notices](../../THIRD_PARTY_NOTICES.md) before selling a product.

## Web configuration over Wi-Fi

Lets you change the settings from a phone while the board stays connected to the console. Wi-Fi only runs in web-config mode, never while playing. It needs a 2.4 GHz network.

Set it up once, over USB:

1. Connect the board to a computer in web-config mode and open `http://192.168.7.1`.
2. In Configuration > Wi-Fi Configuration, enter the network, its password and a PIN of at least 6 characters.
3. Save and reboot. In web-config mode the same page shows the IP address of the board.

Then, on the console:

1. Hold Options + Square + Triangle for 4 seconds on the controller. The board restarts in web-config mode and joins the network.
2. Open `http://gp2040-ce.local` or the IP address on the phone and enter the PIN. Reserve the address in your router to keep it from changing.
3. Save, then use Reboot > Controller to go back to the game.

| Board LED  | Wi-Fi                                   |
| ---------- | --------------------------------------- |
| Slow blink | Connecting                              |
| On         | Connected                               |
| Fast blink | Error; the USB page shows the cause     |

- The board returns to gamepad mode after 5 minutes without use. A visible page counts as use. Opening the page over USB turns this off until the next restart.
- The network, its password and the PIN can only be changed over USB. Resetting the settings erases them.
- The PIN and the settings travel over your network without encryption, and are stored unencrypted on the board.
- Guest networks and routers with client isolation block access from the phone.
