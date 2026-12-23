const themeLib = require('./utils/theme');

App({
  onLaunch() {
    themeLib.applySystemTheme(themeLib.getTheme());
  }
});
