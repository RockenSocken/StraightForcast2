var Clay = require('pebble-clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

var SETTINGS_KEY = 'straightForecastSettings';
var CACHE_KEY = 'straightForecastCache';
var CACHE_MAX_AGE = 3 * 60 * 60 * 1000;
var BATTERY_SETTINGS_MIGRATION_KEY = 'straightForecastBatteryMigrationV2';

var defaults = {
  useCelsius: false,
  dateDDMM: true,
  showBattery: true,
  theme: 0,
  forecastCount: 3,
  use24h: false
};

function normalizeTheme(value) {
  var theme = parseInt(value, 10);
  return (theme >= 0 && theme <= 4) ? theme : 0;
}

function settingIsTrue(value) {
  return value === true || value === 1 || value === '1' || value === 'true';
}

function loadSettings() {
  try {
    var saved = JSON.parse(localStorage.getItem(SETTINGS_KEY) || '{}');
    Object.keys(defaults).forEach(function(key) {
      if (typeof saved[key] === 'undefined') saved[key] = defaults[key];
    });
    return saved;
  } catch (e) {
    return defaults;
  }
}

function weatherCategory(code) {
  if (code === 0) return 0;
  if (code === 1 || code === 2) return 1;
  if (code === 3 || code === 45 || code === 48) return 2;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return 3;
  if ((code >= 71 && code <= 77) || (code >= 85 && code <= 86)) return 4;
  if (code >= 95) return 5;
  return 2;
}

function formatHour(iso, use24h, isNow) {
  if (isNow) return 'NOW';
  var date = new Date(iso);
  var hour = date.getHours();
  if (use24h) {
    return ('0' + hour).slice(-2) + ':00';
  }
  var suffix = hour >= 12 ? 'PM' : 'AM';
  var h = hour % 12;
  if (h === 0) h = 12;
  return String(h) + suffix;
}

function sendSettings(settings) {
  Pebble.sendAppMessage({
    KEY_USE_CELSIUS: settings.useCelsius ? 1 : 0,
    KEY_DATE_DDMM: settings.dateDDMM ? 1 : 0,
    KEY_THEME: normalizeTheme(settings.theme),
    KEY_FORECAST_COUNT: 3,
    KEY_USE_24H: settings.use24h ? 1 : 0
  });
}

function sendCachedWeather() {
  try {
    var cache = JSON.parse(localStorage.getItem(CACHE_KEY));
    if (cache && cache.message &&
        (!cache.savedAt || Date.now() - cache.savedAt <= CACHE_MAX_AGE)) {
      Pebble.sendAppMessage(cache.message);
    }
  } catch (e) {}
}

function fetchWeather() {
  var settings = loadSettings();

  navigator.geolocation.getCurrentPosition(function(position) {
    var lat = position.coords.latitude;
    var lon = position.coords.longitude;
    var unit = settings.useCelsius ? 'celsius' : 'fahrenheit';

    var url =
      'https://api.open-meteo.com/v1/forecast' +
      '?latitude=' + encodeURIComponent(lat) +
      '&longitude=' + encodeURIComponent(lon) +
      '&current=temperature_2m,weather_code' +
      '&hourly=temperature_2m,weather_code' +
      '&temperature_unit=' + unit +
      '&forecast_days=2' +
      '&timezone=auto';

    var xhr = new XMLHttpRequest();
    xhr.timeout = 15000;
    xhr.onload = function() {
      if (xhr.status < 200 || xhr.status >= 300) {
        sendCachedWeather();
        return;
      }

      var data = JSON.parse(xhr.responseText);
      var message = {};
      var count = 3;

      message.KEY_TEMPERATURE_0 = Math.round(data.current.temperature_2m);
      message.KEY_WEATHER_0 = weatherCategory(data.current.weather_code);
      message.KEY_TIME_0 = 'NOW';

      var now = new Date(data.current.time).getTime();
      var startIndex = 0;
      for (var j = 0; j < data.hourly.time.length; j++) {
        if (new Date(data.hourly.time[j]).getTime() >= now) {
          startIndex = j;
          break;
        }
      }

      // Use three-hour steps after the current conditions.
      for (var i = 1; i < count; i++) {
        var index = Math.min(startIndex + i * 3, data.hourly.time.length - 1);
        message['KEY_TEMPERATURE_' + i] = Math.round(data.hourly.temperature_2m[index]);
        message['KEY_WEATHER_' + i] = weatherCategory(data.hourly.weather_code[index]);
        message['KEY_TIME_' + i] = formatHour(data.hourly.time[index], settings.use24h, false);
      }

      localStorage.setItem(CACHE_KEY, JSON.stringify({
        savedAt: Date.now(),
        message: message
      }));

      Pebble.sendAppMessage(message);
    };

    xhr.onerror = sendCachedWeather;
    xhr.ontimeout = sendCachedWeather;
    xhr.open('GET', url, true);
    xhr.send();
  }, function() {
    sendCachedWeather();
  }, {
    timeout: 15000,
    maximumAge: 300000,
    enableHighAccuracy: false
  });
}

Pebble.addEventListener('ready', function() {
  var settings = loadSettings();

  // Reset a stale hidden-battery value once for Version 6.3.2.
  // The user can still turn the battery indicator off afterward.
  if (localStorage.getItem(BATTERY_SETTINGS_MIGRATION_KEY) !== 'done') {
    settings.showBattery = true;
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(settings));
    localStorage.setItem(BATTERY_SETTINGS_MIGRATION_KEY, 'done');
  }

  sendSettings(settings);
  sendCachedWeather();
  fetchWeather();
});

Pebble.addEventListener('appmessage', function(event) {
  if (event.payload.KEY_REFRESH) fetchWeather();
});


Pebble.addEventListener('showConfiguration', function() {
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function(event) {
  if (!event || !event.response) {
    return;
  }

  // Clay v1 returns keys using the numeric message-key IDs by default.
  var dict = clay.getSettings(event.response);

  var settings = {
    useCelsius: settingIsTrue(dict[30]),
    dateDDMM: settingIsTrue(dict[31]),
    showBattery: true,
    theme: normalizeTheme(dict[33]),
    forecastCount: 3,
    use24h: settingIsTrue(dict[35])
  };

  localStorage.setItem(SETTINGS_KEY, JSON.stringify(settings));

  // Send exactly one settings message to the watch.
  Pebble.sendAppMessage({
    KEY_USE_CELSIUS: settings.useCelsius ? 1 : 0,
    KEY_DATE_DDMM: settings.dateDDMM ? 1 : 0,
    KEY_THEME: settings.theme,
    KEY_FORECAST_COUNT: 3,
    KEY_USE_24H: settings.use24h ? 1 : 0
  }, function() {
    fetchWeather();
  }, function(error) {
    console.log('Settings send failed: ' + JSON.stringify(error));
  });
});
