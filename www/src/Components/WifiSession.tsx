import { FormEvent, useEffect, useState } from 'react';
import { Button, Form, Modal } from 'react-bootstrap';
import { useTranslation } from 'react-i18next';

import Http from '../Services/Http';
import WebApi, { baseUrl } from '../Services/WebApi';
import useLoginStore from '../Store/useLoginStore';

// The board returns to gamepad mode after 5 minutes without calls over Wi-Fi
const KEEP_ALIVE_MS = 60000;

// Asks for the PIN when the board requires it, and keeps the board in web-config mode
// while the page is visible.
export default function WifiSession() {
	const { t } = useTranslation('');
	const loginRequired = useLoginStore((state) => state.loginRequired);
	const [pin, setPin] = useState('');
	const [error, setError] = useState('');
	const [checking, setChecking] = useState(false);

	useEffect(() => {
		const keepAlive = () => {
			if (document.visibilityState === 'visible' && Http.isLoggedIn()) {
				WebApi.keepAlive();
			}
		};
		const interval = setInterval(keepAlive, KEEP_ALIVE_MS);
		document.addEventListener('visibilitychange', keepAlive);
		return () => {
			clearInterval(interval);
			document.removeEventListener('visibilitychange', keepAlive);
		};
	}, []);

	const submit = async (event: FormEvent) => {
		event.preventDefault();
		if (checking) return;
		setChecking(true);
		setError('');
		try {
			const { success, retryAfter } = await Http.login(baseUrl, pin);
			if (success) {
				setPin('');
			} else {
				setError(
					retryAfter
						? t('WifiPage:login-locked', { seconds: retryAfter })
						: t('WifiPage:login-wrong-pin'),
				);
			}
		} catch (err) {
			setError(t('WifiPage:login-unreachable'));
		} finally {
			setChecking(false);
		}
	};

	return (
		<Modal show={loginRequired} backdrop="static" keyboard={false} centered>
			<Form onSubmit={submit}>
				<Modal.Header>
					<Modal.Title>{t('WifiPage:login-title')}</Modal.Title>
				</Modal.Header>
				<Modal.Body>
					<p>{t('WifiPage:login-text')}</p>
					<Form.Group controlId="login-pin">
						<Form.Label>{t('WifiPage:pin-label')}</Form.Label>
						<Form.Control
							type="password"
							autoComplete="current-password"
							autoFocus
							maxLength={32}
							value={pin}
							isInvalid={Boolean(error)}
							onChange={(event) => setPin(event.target.value)}
						/>
						<Form.Control.Feedback type="invalid">
							{error}
						</Form.Control.Feedback>
					</Form.Group>
				</Modal.Body>
				<Modal.Footer>
					<Button type="submit">
						{checking
							? t('WifiPage:login-checking')
							: t('WifiPage:login-button')}
					</Button>
				</Modal.Footer>
			</Form>
		</Modal>
	);
}
