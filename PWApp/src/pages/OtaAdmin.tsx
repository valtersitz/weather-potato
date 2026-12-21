import { useState, useEffect, useRef } from 'react';
import { Card } from '../components/ui/Card';
import { Button } from '../components/ui/Button';
import { loadAllPotatoConfigs } from '../services/localConnectionService';
import { RELAY_URL } from '../utils/constants';
import type { PotatoConfig } from '../types';

// Unlisted route (not linked from the burger menu or anywhere else) — the
// password below is a simple gate against someone stumbling onto the URL,
// NOT real auth. The actual security boundary is still the device's own
// otaToken check in main.cpp's ota_request handler; this page can't bypass
// that, it just makes it convenient to enter correctly from anywhere.
const PASSWORD_STORAGE_KEY = 'ota_admin_password';
// Change this before relying on it for anything — a hardcoded client-side
// string is exactly as secure as "security through obscurity of the URL"
// was on its own, just with one extra step.
const ADMIN_PASSWORD = 'weatherpotato-ota';

interface OtaProgress {
  status: string;
  progress: number;
  message?: string;
}

export const OtaAdmin = () => {
  const [unlocked, setUnlocked] = useState(false);
  const [passwordInput, setPasswordInput] = useState('');
  const [passwordError, setPasswordError] = useState('');

  const [potatoes, setPotatoes] = useState<PotatoConfig[]>([]);
  const [selectedDeviceId, setSelectedDeviceId] = useState('');
  const [firmwareUrl, setFirmwareUrl] = useState('');
  const [otaToken, setOtaToken] = useState('');

  const [sending, setSending] = useState(false);
  const [progress, setProgress] = useState<OtaProgress | null>(null);
  const [error, setError] = useState('');

  const wsRef = useRef<WebSocket | null>(null);

  useEffect(() => {
    if (localStorage.getItem(PASSWORD_STORAGE_KEY) === ADMIN_PASSWORD) {
      setUnlocked(true);
    }
    setPotatoes(loadAllPotatoConfigs());

    return () => {
      wsRef.current?.close();
    };
  }, []);

  const handleUnlock = () => {
    if (passwordInput === ADMIN_PASSWORD) {
      localStorage.setItem(PASSWORD_STORAGE_KEY, passwordInput);
      setUnlocked(true);
      setPasswordError('');
    } else {
      setPasswordError('Wrong password');
    }
  };

  const handleSendUpdate = () => {
    if (!selectedDeviceId || !firmwareUrl || !otaToken) {
      setError('Pick a potato and fill in both the firmware URL and the OTA token.');
      return;
    }

    setError('');
    setProgress(null);
    setSending(true);

    const ws = new WebSocket(RELAY_URL);
    wsRef.current = ws;

    ws.onopen = () => {
      // Subscribe first — ota_progress is broadcast to subscribers only,
      // same mechanism as the main dashboard's weather push updates.
      ws.send(JSON.stringify({ type: 'subscribe', device_id: selectedDeviceId }));
      ws.send(JSON.stringify({
        type: 'ota_request',
        device_id: selectedDeviceId,
        url: firmwareUrl,
        token: otaToken
      }));
    };

    ws.onmessage = (event) => {
      try {
        const msg = JSON.parse(event.data);
        if (msg.type === 'ota_progress' && msg.device_id === selectedDeviceId) {
          setProgress({ status: msg.status, progress: msg.progress, message: msg.message });
          if (msg.status === 'success' || msg.status === 'error') {
            setSending(false);
          }
        } else if (msg.type === 'error') {
          setError(msg.error || 'Unknown error from relay');
          setSending(false);
        }
      } catch {
        // ignore malformed messages
      }
    };

    ws.onerror = () => {
      setError('Could not reach the relay server.');
      setSending(false);
    };
  };

  if (!unlocked) {
    return (
      <div className="min-h-screen flex items-center justify-center p-4">
        <Card className="max-w-sm w-full">
          <h1 className="text-xl font-bold mb-4">OTA Admin</h1>
          <input
            type="password"
            className="w-full border rounded-lg px-3 py-2 mb-3"
            placeholder="Password"
            value={passwordInput}
            onChange={(e) => setPasswordInput(e.target.value)}
            onKeyDown={(e) => e.key === 'Enter' && handleUnlock()}
          />
          {passwordError && <p className="text-error text-sm mb-3">{passwordError}</p>}
          <Button onClick={handleUnlock}>Unlock</Button>
        </Card>
      </div>
    );
  }

  return (
    <div className="min-h-screen p-4">
      <div className="max-w-xl mx-auto">
        <h1 className="text-2xl font-bold mb-6">OTA Firmware Update</h1>

        <Card className="mb-4">
          <label className="block text-sm font-medium mb-1">Potato</label>
          <select
            className="w-full border rounded-lg px-3 py-2 mb-4"
            value={selectedDeviceId}
            onChange={(e) => setSelectedDeviceId(e.target.value)}
          >
            <option value="">Select a potato...</option>
            {potatoes.map((p) => (
              <option key={p.device_id} value={p.device_id}>
                {p.name ?? p.device_id} ({p.device_id})
              </option>
            ))}
          </select>
          {potatoes.length === 0 && (
            <p className="text-sm text-gray-500 mb-4">
              No potatoes found in this browser's storage. You need at least one onboarded here
              to know its device ID — or type it in directly below.
            </p>
          )}

          <label className="block text-sm font-medium mb-1">Firmware URL (GitHub Release asset)</label>
          <input
            type="text"
            className="w-full border rounded-lg px-3 py-2 mb-4"
            placeholder="https://github.com/you/repo/releases/download/v1.2.0/firmware.bin"
            value={firmwareUrl}
            onChange={(e) => setFirmwareUrl(e.target.value)}
          />

          <label className="block text-sm font-medium mb-1">OTA Token</label>
          <input
            type="text"
            className="w-full border rounded-lg px-3 py-2 mb-1"
            placeholder="From the device's serial monitor at boot"
            value={otaToken}
            onChange={(e) => setOtaToken(e.target.value)}
          />
          <p className="text-xs text-gray-400 mb-4">
            Only shown via Serial at boot right now — note it down before you leave the device,
            there's no remote way to retrieve it yet.
          </p>

          <Button onClick={handleSendUpdate} disabled={sending}>
            {sending ? 'Updating...' : 'Send Update'}
          </Button>

          {error && (
            <div className="mt-4 p-3 bg-error/10 rounded-xl text-error text-sm">{error}</div>
          )}

          {progress && (
            <div className="mt-4">
              <div className="w-full bg-gray-200 rounded-full h-3 overflow-hidden mb-2">
                <div
                  className="h-full bg-gradient-to-r from-primary to-secondary transition-all duration-500"
                  style={{ width: `${progress.progress}%` }}
                />
              </div>
              <p className="text-sm text-gray-600">
                {progress.status} — {progress.progress}%
                {progress.message ? ` (${progress.message})` : ''}
              </p>
            </div>
          )}
        </Card>
      </div>
    </div>
  );
};
