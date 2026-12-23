// This is modeled after Axios to make an easier transition, so this may need more buildout
// if more than simple GET and POST requests are required.

import useLoginStore from '../Store/useLoginStore';

type GetOptions = {
	headers?: Record<string, string>;
	signal?: AbortSignal;
};

type LoginResult = {
	success: boolean;
	retryAfter?: number;
};

const TOKEN_KEY = 'apiToken';
const API_PATH = '/api/';

// Over Wi-Fi the board answers 401 until the PIN is given, then expects the token in the
// path: /api/~<token>/<name>. Over USB it never asks.
const getToken = () => sessionStorage.getItem(TOKEN_KEY);

const addToken = (url: string, token: string | null) =>
	token ? url.replace(API_PATH, `${API_PATH}~${token}/`) : url;

let pendingLogin: Promise<void> | null = null;
let finishLogin: () => void = () => undefined;

const waitForLogin = () => {
	if (!pendingLogin) {
		pendingLogin = new Promise((resolve) => {
			finishLogin = resolve;
		});
		useLoginStore.setState({ loginRequired: true });
	}
	return pendingLogin;
};

class Http {
	// Every call to the board must go through here
	async request(url: string, init: RequestInit = {}): Promise<Response> {
		for (;;) {
			const token = getToken();
			const response = await fetch(addToken(url, token), init);
			if (response.status !== 401) {
				return response;
			}
			// If another call logged in meanwhile, just repeat with the new token
			if (getToken() === token) {
				await waitForLogin();
			}
		}
	}

	async login(baseUrl: string, pin: string): Promise<LoginResult> {
		const response = await fetch(`${baseUrl}${API_PATH}login`, {
			method: 'POST',
			headers: { 'Content-Type': 'application/json' },
			body: JSON.stringify({ pin }),
		});
		const { success, token, retryAfter } = await response.json();
		if (success) {
			sessionStorage.setItem(TOKEN_KEY, token);
			useLoginStore.setState({ loginRequired: false });
			pendingLogin = null;
			finishLogin();
		}
		return { success, retryAfter };
	}

	isLoggedIn() {
		return getToken() !== null && pendingLogin === null;
	}

	async get(url: string, { headers = {}, signal }: GetOptions = {}) {
		try {
			const response = await this.request(url, {
				method: 'GET',
				headers: {
					'Content-Type': 'application/json',
					...headers,
				},
				signal,
			});

			const json = await response.json();
			return Promise.resolve({ data: json });
		} catch (err) {
			return Promise.reject(err);
		}
	}

	async post(url: string, body: unknown, headers: object = {}) {
		try {
			const response = await this.request(url, {
				method: 'POST',
				headers: {
					'Content-Type': 'application/json',
					...headers,
				},
				body: JSON.stringify(body),
			});

			const json = await response.json();
			return Promise.resolve({ data: json });
		} catch (err) {
			return Promise.reject(err);
		}
	}
}

export default new Http();
