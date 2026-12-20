interface BoardMirrorCardProps {
  temperature: number;
  condition: string;
  feelsLike?: number;
  humidity?: number;
  rainChance1h?: number;
  dayMin?: number;
  dayMax?: number;
  t: (key: string) => string;
}

/**
 * Mirrors the bedside TFT screen's layout (see display_driver.cpp) so a
 * screen-equipped potato's phone view matches what's on the night table.
 * Only rendered when the /weather response carries an "extended" object —
 * that's how the dashboard tells a screen potato apart from a plain one.
 */
export const BoardMirrorCard = ({
  temperature,
  condition,
  feelsLike,
  humidity,
  rainChance1h,
  dayMin,
  dayMax,
  t
}: BoardMirrorCardProps) => {
  return (
    <div className="text-center mt-6">
      <div className="text-7xl font-bold gradient-text mb-1">
        {Math.round(temperature)}°C
      </div>
      <div className="text-2xl text-gray-600 capitalize mb-2">
        {condition.replace(/_/g, ' ')}
      </div>
      {feelsLike !== undefined && (
        <div className="text-sm text-gray-500 mb-4">
          {t('dashboard.feelsLike')} {Math.round(feelsLike)}°C
        </div>
      )}

      <div className="grid grid-cols-2 gap-3 max-w-xs mx-auto text-sm">
        {rainChance1h !== undefined && (
          <div className="bg-white/60 rounded-xl py-2 px-3">
            <div className="text-gray-400">{t('dashboard.rainChance1h')}</div>
            <div className="font-bold text-gray-700">{rainChance1h}%</div>
          </div>
        )}
        {humidity !== undefined && (
          <div className="bg-white/60 rounded-xl py-2 px-3">
            <div className="text-gray-400">💧 {t('dashboard.humidity')}</div>
            <div className="font-bold text-gray-700">{humidity}%</div>
          </div>
        )}
      </div>

      {dayMin !== undefined && dayMax !== undefined && (
        <div className="mt-4 text-sm text-gray-500">
          {t('dashboard.today')}: {Math.round(dayMin)}°C / {Math.round(dayMax)}°C
        </div>
      )}
    </div>
  );
};
