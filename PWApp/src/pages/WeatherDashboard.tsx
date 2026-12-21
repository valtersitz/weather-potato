import { useState, useEffect } from 'react';
import { useNavigate } from 'react-router-dom';
import { Card } from '../components/ui/Card';
import { Button } from '../components/ui/Button';
import { Loader } from '../components/ui/Loader';
import { WeatherPotato } from '../components/weather/WeatherPotato';
import { BoardMirrorCard } from '../components/weather/BoardMirrorCard';
import { loadPotatoConfig, clearPotatoConfig } from '../services/localConnectionService';
import { connectionService } from '../services/connectionService';
import { useI18n } from '../hooks/useI18n';
import type { PotatoConfig, Language } from '../types';

interface WeatherResponse {
  device_id: string;
  condition: string;
  temperature: number;
  symbol: number;
  location: {
    latitude: number;
    longitude: number;
  };
  timestamp: number;
  // Only present on screen-equipped potatoes — see main.cpp's HAS_SCREEN
  // build. Presence (not a separate flag) is what drives the mirror layout.
  extended?: {
    feels_like: number;
    humidity: number;
    rain_chance_1h: number;
    rain_next_1h_mm: number;
    day_min: number;
    day_max: number;
    day_weather_code: number;
    day_precip_mm: number;
  };
}

export const WeatherDashboard = () => {
  const navigate = useNavigate();
  const { t, language, setLanguage } = useI18n();
  const [config, setConfig] = useState<PotatoConfig | null>(null);
  const [weather, setWeather] = useState<WeatherResponse | null>(null);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState<string>('');
  const [showDebug, setShowDebug] = useState(false);
  const [showMenu, setShowMenu] = useState(false);
  // Start in "waiting for touch" mode — user must touch the physical potato
  const [waitingForTouch, setWaitingForTouch] = useState(true);

  useEffect(() => {
    const savedConfig = loadPotatoConfig();
    if (!savedConfig || !savedConfig.setup_complete) {
      navigate('/');
      return;
    }
    setConfig(savedConfig);
    connectionService.init(savedConfig);
  }, [navigate]);

  // Listen for push events from the physical potato touch
  useEffect(() => {
    if (!config) return;

    const unsubscribe = connectionService.onPush((weatherData: WeatherResponse) => {
      console.log('[Dashboard] 🥔 Push received — updating weather:', weatherData);
      setWeather(weatherData);
      setWaitingForTouch(false);
      setLoading(false);
      setError('');
    });

    return unsubscribe;
  }, [config]);

  const fetchWeather = async () => {
    if (!config) return;

    try {
      setLoading(true);
      setError('');

      console.log('[Dashboard] Fetching weather via relay for device:', config.device_id);
      const data: WeatherResponse = await connectionService.request('GET', '/weather');
      console.log('[Dashboard] Weather data:', data);

      setWeather(data);
      setWaitingForTouch(false);
    } catch (err) {
      console.error('[Dashboard] Error fetching weather:', err);
      setError(err instanceof Error ? err.message : 'Failed to fetch weather');
    } finally {
      setLoading(false);
    }
  };

  if (!config) {
    return (
      <div className="min-h-screen flex items-center justify-center">
        <Loader />
      </div>
    );
  }

  return (
    <div className="min-h-screen bg-gradient-to-br from-primary-light via-accent/30 to-secondary-light p-4">
      <div className="max-w-4xl mx-auto">
        {/* Header */}
        <div className="flex items-center justify-between mb-6">
          <h1 className="text-3xl font-bold gradient-text">
            🥔 {t('dashboard.title')}
          </h1>
          <div className="flex gap-2 items-center">
            <Button
              variant="secondary"
              onClick={() => navigate('/map')}
            >
              🗺️ {t('dashboard.map')}
            </Button>
            {/* Burger menu button */}
            <button
              onClick={() => setShowMenu(true)}
              className="w-10 h-10 flex flex-col items-center justify-center gap-1.5 rounded-xl bg-white/60 hover:bg-white/80 transition-colors"
              aria-label={t('dashboard.menu')}
            >
              <span className="block w-5 h-0.5 bg-gray-600 rounded" />
              <span className="block w-5 h-0.5 bg-gray-600 rounded" />
              <span className="block w-5 h-0.5 bg-gray-600 rounded" />
            </button>
          </div>
        </div>

        {/* Main Weather Card */}
        <Card className="mb-6">
          {waitingForTouch ? (
            /* Touch prompt */
            <div className="flex flex-col items-center justify-center py-12 text-center">
              <div
                className="text-8xl mb-6 cursor-pointer select-none transition-transform active:scale-90 hover:scale-105"
                onClick={fetchWeather}
                title={t('dashboard.tapToFetch')}
              >
                🥔
              </div>
              <h2 className="text-2xl font-bold gradient-text mb-3">
                {t('dashboard.touchPrompt')}
              </h2>
              <p className="text-gray-500 text-sm mb-6 max-w-xs">
                {t('dashboard.touchPromptDesc')}
              </p>
              {loading && (
                <div className="flex flex-col items-center gap-3">
                  <Loader />
                  <p className="text-gray-500 text-sm">{t('dashboard.fetching')}</p>
                </div>
              )}
              {error && (
                <div className="mt-4 p-3 bg-error/10 rounded-xl text-error text-sm">
                  {error}
                </div>
              )}
            </div>
          ) : loading && !weather ? (
            <div className="flex flex-col items-center justify-center py-12">
              <Loader />
              <p className="mt-4 text-gray-600">{t('dashboard.fetchingWeatherData')}</p>
            </div>
          ) : error && !weather ? (
            <div className="text-center py-12">
              <div className="text-6xl mb-4">📡</div>
              <h2 className="text-2xl font-bold text-error mb-2">
                {t('dashboard.deviceUnreachable')}
              </h2>
              <p className="text-gray-600 mb-6">{error}</p>
              <div className="flex flex-col gap-3 max-w-xs mx-auto">
                <Button onClick={fetchWeather}>
                  {t('dashboard.tryAgain')}
                </Button>
                <Button
                  variant="secondary"
                  onClick={() => { clearPotatoConfig(); navigate('/'); }}
                >
                  {t('dashboard.reconfigure')}
                </Button>
              </div>
            </div>
          ) : weather ? (
            <div>
              <WeatherPotato
                condition={weather.condition}
                temperature={weather.temperature}
                onRefresh={loading ? undefined : fetchWeather}
              />

              {weather.extended ? (
                <BoardMirrorCard
                  temperature={weather.temperature}
                  condition={weather.condition}
                  feelsLike={weather.extended.feels_like}
                  humidity={weather.extended.humidity}
                  rainChance1h={weather.extended.rain_chance_1h}
                  dayMin={weather.extended.day_min}
                  dayMax={weather.extended.day_max}
                  t={t}
                />
              ) : (
                <div className="text-center mt-6">
                  <div className="text-7xl font-bold gradient-text mb-2">
                    {Math.round(weather.temperature)}°C
                  </div>
                  <div className="text-2xl text-gray-600 capitalize mb-4">
                    {weather.condition.replace(/_/g, ' ')}
                  </div>
                </div>
              )}

              <div className="text-center mt-2">
                <div className="text-sm text-gray-500">
                  📍 {weather.location.latitude.toFixed(4)}, {weather.location.longitude.toFixed(4)}
                </div>
                <div className="text-xs text-gray-400 mt-2">
                  {t('dashboard.lastUpdated')}: {new Date(weather.timestamp).toLocaleTimeString()}
                </div>
              </div>

              <p className="text-center text-xs text-gray-400 mt-6">
                {t('dashboard.refreshHint')}
              </p>
            </div>
          ) : null}
        </Card>

        {/* Debug Panel */}
        {weather && (
          <Card className="bg-gray-900 text-green-400 font-mono text-sm">
            <button
              onClick={() => setShowDebug(!showDebug)}
              className="w-full flex items-center justify-between p-2 hover:bg-gray-800 rounded"
            >
              <span className="font-bold">📊 {t('dashboard.rawData')}</span>
              <span>{showDebug ? '▼' : '▶'}</span>
            </button>

            {showDebug && (
              <pre className="mt-4 overflow-x-auto p-4 bg-black rounded">
                {JSON.stringify(weather, null, 2)}
              </pre>
            )}
          </Card>
        )}

        {/* Bottom actions */}
        <div className="mt-4 flex justify-center gap-3">
          {!waitingForTouch && (
            <Button variant="secondary" onClick={fetchWeather} disabled={loading}>
              🔄 {t('dashboard.refresh')}
            </Button>
          )}
        </div>

        {/* Device Info */}
        <div className="mt-4 text-center text-xs text-gray-500">
          <p>{t('dashboard.deviceLabel')}: {config.name ?? config.device_id}</p>
        </div>
      </div>

      {/* Burger menu overlay */}
      {showMenu && (
        <>
          {/* Backdrop */}
          <div
            className="fixed inset-0 bg-black/40 z-40"
            onClick={() => setShowMenu(false)}
          />
          {/* Drawer */}
          <div className="fixed top-0 right-0 h-full w-64 bg-white shadow-2xl z-50 flex flex-col">
            <div className="flex items-center justify-between px-5 py-4 border-b border-gray-100">
              <span className="font-bold text-gray-800">{t('dashboard.menu')}</span>
              <button
                onClick={() => setShowMenu(false)}
                className="text-2xl text-gray-400 hover:text-gray-600 leading-none"
                aria-label={t('common.close')}
              >
                ✕
              </button>
            </div>
            <nav className="flex-1 py-3">
              {[
                { emoji: '🥔', label: t('dashboard.myPotatoes'), path: '/potatoes' },
                { emoji: '🔬', label: t('dashboard.testLightSound'), path: '/test' },
              ].map(item => (
                <button
                  key={item.path}
                  onClick={() => { setShowMenu(false); navigate(item.path); }}
                  className="w-full flex items-center gap-3 px-5 py-4 text-left text-gray-700 hover:bg-gray-50 transition-colors"
                >
                  <span className="text-xl">{item.emoji}</span>
                  <span className="font-medium">{item.label}</span>
                </button>
              ))}
            </nav>
            {/* Language toggle — same two "personalities" principle as the
                screen build flag, just switched at runtime instead of compile time */}
            <div className="px-5 py-4 border-t border-gray-100">
              <div className="text-xs text-gray-400 mb-2">{t('dashboard.language')}</div>
              <div className="flex gap-2">
                {(['en', 'fr'] as Language[]).map(lang => (
                  <button
                    key={lang}
                    onClick={() => {
                      setLanguage(lang);
                      // Best-effort: only screen-equipped potatoes have this
                      // endpoint: !HAS_SCREEN builds compile it out entirely,
                      // so a plain potato just 404s here — fine, ignored.
                      connectionService.request('POST', '/language', { language: lang }).catch(() => {});
                    }}
                    className={`flex-1 py-2 rounded-lg text-sm font-medium transition-colors ${
                      language === lang
                        ? 'bg-primary text-white'
                        : 'bg-gray-100 text-gray-600 hover:bg-gray-200'
                    }`}
                  >
                    {lang === 'en' ? 'English' : 'Français'}
                  </button>
                ))}
              </div>
            </div>
          </div>
        </>
      )}
    </div>
  );
};
