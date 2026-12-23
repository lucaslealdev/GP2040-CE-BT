export default {
	'header-text': 'Wi-Fi Configuration',
	'intro-text':
		'Lets you open this page from a phone or computer on your network while the board is in web-config mode. Wi-Fi stays off while you play. Changes take effect after a reboot.',
	'band-text':
		'Use a 2.4 GHz network. The board cannot see 5 GHz networks. Once connected, open http://gp2040-ce.local or the address shown above.',
	'security-text':
		'The PIN and this page travel over your network without encryption. Use a PIN that you do not use anywhere else.',
	'not-supported': 'This board does not support web configuration over Wi-Fi.',
	'usb-only':
		'You opened this page over Wi-Fi. To change these settings, connect the board to a computer over USB and open http://192.168.7.1.',
	'enabled-label': 'Enable web configuration over Wi-Fi',
	'ssid-label': 'Network name (SSID)',
	'ssid-error':
		'Enter the network name exactly as your router shows it, up to 32 characters. Accented characters count as two or more.',
	'open-network-label': 'This network has no password',
	'password-label': 'Network password',
	'password-error': 'The password must have 8 to 63 characters.',
	'password-missing-error':
		'Enter the password of this network, or select that it has none.',
	'pin-label': 'PIN',
	'pin-help':
		'You will be asked for it when you open this page over Wi-Fi. If you forget it, set a new one here over USB.',
	'pin-error': 'Choose a PIN with 6 to 32 letters or digits.',
	'unchanged-placeholder': 'Leave blank to keep the current one',
	'status-header': 'Wi-Fi Status',
	'status-ip': 'IP address',
	'status-mac': 'MAC address',
	'status-signal': 'Signal',
	'status-dbm': '{{value}} dBm',
	'state-off': 'Off',
	'state-connecting': 'Connecting',
	'state-connected': 'Connected',
	'state-error': 'Not connected',
	'error-radio':
		'The radio did not start. Disconnect the board from power and try again.',
	'error-auth':
		'The network refused the password. Enter it again, save and reboot.',
	'error-not-found':
		'Network not found. Check its name, that it is a 2.4 GHz network, and that the board is within range. Trying again every 10 seconds.',
	'error-failed':
		'Could not join the network. Check the password and the signal. Trying again every 10 seconds.',
	'error-lost': 'The connection was lost. Trying again every 10 seconds.',
	'error-subnet':
		'This network uses the same addresses as the USB connection (192.168.7.x). Change the address range in your router and reboot the board.',
	'login-title': 'Enter the PIN',
	'login-text': 'Use the PIN you chose on the Wi-Fi page.',
	'login-button': 'Continue',
	'login-checking': 'Checking...',
	'login-wrong-pin':
		'That is not the PIN. Try again, or set a new one over USB.',
	'login-locked': 'Too many wrong attempts. Try again in {{seconds}} seconds.',
	'login-unreachable':
		'The board did not answer. Check that it is still in web-config mode and try again.',
};
