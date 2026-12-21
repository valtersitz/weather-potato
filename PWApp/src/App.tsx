import { BrowserRouter, Routes, Route, Navigate } from 'react-router-dom';
import { OnboardingFlow } from './components/onboarding/OnboardingFlow';
import { OnboardingComplete } from './pages/OnboardingComplete';
import { WeatherDashboard } from './pages/WeatherDashboard';
import { MapPage } from './pages/MapPage';
import { TestPage } from './pages/TestPage';
import { MyPotatoesPage } from './pages/MyPotatoesPage';
import { OtaAdmin } from './pages/OtaAdmin';
import { loadPotatoConfig } from './services/localConnectionService';

function App() {
  return (
    <BrowserRouter>
      <Routes>
        {/* Onboarding flow */}
        <Route path="/" element={<OnboardingFlow />} />
        <Route path="/onboarding-complete" element={<OnboardingComplete />} />

        {/* Main app pages */}
        <Route
          path="/dashboard"
          element={
            <ProtectedRoute>
              <WeatherDashboard />
            </ProtectedRoute>
          }
        />

        <Route
          path="/map"
          element={
            <ProtectedRoute>
              <MapPage />
            </ProtectedRoute>
          }
        />

        <Route
          path="/test"
          element={
            <ProtectedRoute>
              <TestPage />
            </ProtectedRoute>
          }
        />

        <Route
          path="/potatoes"
          element={
            <ProtectedRoute>
              <MyPotatoesPage />
            </ProtectedRoute>
          }
        />

        {/* Unlisted OTA admin tool — own password gate, deliberately not
            linked from any menu and not wrapped in ProtectedRoute (it
            targets arbitrary potatoes, not necessarily this browser's own
            onboarded device). */}
        <Route path="/ota-admin" element={<OtaAdmin />} />

        {/* Fallback */}
        <Route path="*" element={<Navigate to="/" replace />} />
      </Routes>
    </BrowserRouter>
  );
}

/**
 * Protected route that requires device setup to be complete
 */
function ProtectedRoute({ children }: { children: React.ReactNode }) {
  const config = loadPotatoConfig();

  if (!config || !config.setup_complete) {
    return <Navigate to="/" replace />;
  }

  return <>{children}</>;
}

export default App;
