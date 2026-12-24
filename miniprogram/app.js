const themeLib = require('./utils/theme');

App({
  onHide() { require('./utils/hub').suspend(); },
  onLaunch() {
    themeLib.applySystemTheme(themeLib.getTheme());
  }
});
