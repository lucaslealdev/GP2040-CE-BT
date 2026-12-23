import { FormEvent, useEffect, useState } from 'react';
import { Alert, Button, Form } from 'react-bootstrap';
import { useTranslation } from 'react-i18next';

import Section from '../Components/Section';
import WebApi from '../Services/WebApi';

type WifiStatus = {
	supported: boolean;
	editable: boolean;
	enabled: boolean;
	ssid: string;
	hasPassword: boolean;
	hasPin: boolean;
	state: 'off' | 'connecting' | 'connected' | 'error';
	error: string;
	ip: string;
	mac: string;
	rssi: number;
};

type FormValues = {
	enabled: boolean;
	ssid: string;
	password: string;
	openNetwork: boolean;
	pin: string;
};

type FormErrors = Partial<Record<'ssid' | 'password' | 'pin', string>>;

const STATUS_INTERVAL_MS = 5000;

// The board limits these in bytes, and one character can take up to 4
const byteLength = (text: string) => new TextEncoder().encode(text).length;

const toFormValues = (status: WifiStatus): FormValues => ({
	enabled: status.enabled,
	ssid: status.ssid,
	password: '',
	openNetwork: status.ssid !== '' && !status.hasPassword,
	pin: '',
});

const StatusTable = ({ status }: { status: WifiStatus }) => {
	const { t } = useTranslation('');
	const rows = [
		[t('WifiPage:status-ip'), status.ip],
		[t('WifiPage:status-mac'), status.mac],
		[
			t('WifiPage:status-signal'),
			status.rssi ? t('WifiPage:status-dbm', { value: status.rssi }) : '',
		],
	].filter(([, value]) => value);

	return (
		<>
			<p className="mb-2">
				<strong>{t(`WifiPage:state-${status.state}`)}</strong>
			</p>
			{status.error && (
				<p style={{ maxWidth: '65ch' }}>
					{t(`WifiPage:error-${status.error}`)}
				</p>
			)}
			<dl className="mb-0">
				{rows.map(([label, value]) => (
					<div key={label} className="d-flex gap-2">
						<dt>{label}</dt>
						<dd className="mb-1">{value}</dd>
					</div>
				))}
			</dl>
		</>
	);
};

export default function WifiPage() {
	const { t } = useTranslation('');
	const [status, setStatus] = useState<WifiStatus | null>(null);
	const [values, setValues] = useState<FormValues | null>(null);
	const [errors, setErrors] = useState<FormErrors>({});
	const [saveMessage, setSaveMessage] = useState('');

	useEffect(() => {
		let active = true;
		const refresh = async (initial: boolean) => {
			if (!initial && document.visibilityState !== 'visible') return;
			const result: WifiStatus | undefined = await WebApi.getWifiOptions();
			if (!active || !result) return;
			setStatus(result);
			if (initial && result.supported) setValues(toFormValues(result));
		};
		refresh(true);
		const interval = setInterval(() => refresh(false), STATUS_INTERVAL_MS);
		return () => {
			active = false;
			clearInterval(interval);
		};
	}, []);

	if (!status) {
		return (
			<Section title={t('WifiPage:header-text')}>
				{t('Common:loading-text')}
			</Section>
		);
	}

	if (!status.supported || !values) {
		return (
			<Section title={t('WifiPage:header-text')}>
				{t('WifiPage:not-supported')}
			</Section>
		);
	}

	const update = (changes: Partial<FormValues>) => {
		setValues({ ...values, ...changes });
		setSaveMessage('');
	};

	const validate = (): FormErrors => {
		const { enabled, ssid, password, openNetwork, pin } = values;
		const found: FormErrors = {};

		if ((enabled && !ssid) || byteLength(ssid) > 32) {
			found.ssid = t('WifiPage:ssid-error');
		}
		if (!openNetwork) {
			const missing =
				enabled && !password && (!status.hasPassword || ssid !== status.ssid);
			const length = byteLength(password);
			if (missing) {
				found.password = t('WifiPage:password-missing-error');
			} else if (password && (length < 8 || length > 63)) {
				found.password = t('WifiPage:password-error');
			}
		}
		if (
			(enabled && !pin && !status.hasPin) ||
			(pin && (byteLength(pin) < 6 || byteLength(pin) > 32))
		) {
			found.pin = t('WifiPage:pin-error');
		}
		return found;
	};

	const save = async (event: FormEvent) => {
		event.preventDefault();
		const found = validate();
		setErrors(found);
		if (Object.keys(found).length) return;

		const { enabled, ssid, password, openNetwork, pin } = values;
		const result = await WebApi.setWifiOptions({
			enabled,
			ssid,
			// Left out means unchanged
			...(openNetwork ? { password: '' } : password ? { password } : {}),
			...(pin ? { pin } : {}),
		});
		if (!result?.success) {
			setSaveMessage(t('Common:saved-error-message'));
			return;
		}

		setSaveMessage(t('Common:saved-success-message'));
		const saved: WifiStatus | undefined = await WebApi.getWifiOptions();
		if (saved) {
			setStatus(saved);
			setValues(toFormValues(saved));
		}
	};

	const locked = !status.editable;

	return (
		<>
			<Section title={t('WifiPage:status-header')}>
				<StatusTable status={status} />
			</Section>
			<Section title={t('WifiPage:header-text')}>
				<div style={{ maxWidth: '65ch' }}>
					<p>{t('WifiPage:intro-text')}</p>
					<p>{t('WifiPage:band-text')}</p>
					<p>{t('WifiPage:security-text')}</p>
					{locked && <Alert variant="info">{t('WifiPage:usb-only')}</Alert>}
					<Form onSubmit={save} noValidate>
						<fieldset disabled={locked}>
							<Form.Check
								type="switch"
								id="wifi-enabled"
								className="mb-3"
								label={t('WifiPage:enabled-label')}
								checked={values.enabled}
								onChange={(event) => update({ enabled: event.target.checked })}
							/>
							<Form.Group controlId="wifi-ssid" className="mb-3">
								<Form.Label>{t('WifiPage:ssid-label')}</Form.Label>
								<Form.Control
									type="text"
									autoComplete="off"
									value={values.ssid}
									isInvalid={Boolean(errors.ssid)}
									onChange={(event) => update({ ssid: event.target.value })}
								/>
								<Form.Control.Feedback type="invalid">
									{errors.ssid}
								</Form.Control.Feedback>
							</Form.Group>
							<Form.Check
								type="checkbox"
								id="wifi-open"
								className="mb-3"
								label={t('WifiPage:open-network-label')}
								checked={values.openNetwork}
								onChange={(event) =>
									update({ openNetwork: event.target.checked, password: '' })
								}
							/>
							<Form.Group
								controlId="wifi-password"
								className="mb-3"
								hidden={values.openNetwork}
							>
								<Form.Label>{t('WifiPage:password-label')}</Form.Label>
								<Form.Control
									type="password"
									autoComplete="new-password"
									placeholder={
										status.hasPassword
											? t('WifiPage:unchanged-placeholder')
											: ''
									}
									value={values.password}
									isInvalid={Boolean(errors.password)}
									onChange={(event) => update({ password: event.target.value })}
								/>
								<Form.Control.Feedback type="invalid">
									{errors.password}
								</Form.Control.Feedback>
							</Form.Group>
							<Form.Group controlId="wifi-pin" className="mb-3">
								<Form.Label>{t('WifiPage:pin-label')}</Form.Label>
								<Form.Control
									type="password"
									autoComplete="new-password"
									placeholder={
										status.hasPin ? t('WifiPage:unchanged-placeholder') : ''
									}
									value={values.pin}
									isInvalid={Boolean(errors.pin)}
									onChange={(event) => update({ pin: event.target.value })}
								/>
								<Form.Control.Feedback type="invalid">
									{errors.pin}
								</Form.Control.Feedback>
								<Form.Text>{t('WifiPage:pin-help')}</Form.Text>
							</Form.Group>
							{!locked && (
								<Button type="submit">{t('Common:button-save-label')}</Button>
							)}
						</fieldset>
						<div role="status" className="mt-3">
							{saveMessage}
						</div>
					</Form>
				</div>
			</Section>
		</>
	);
}
