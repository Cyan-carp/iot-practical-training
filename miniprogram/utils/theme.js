// 明暗主题：本机缓存 + 页面外框 / 下拉背景 / 状态栏颜色同步
const STORAGE_KEY = 'ui_theme';
const BG = { light: '#f4f6f8', dark: '#141415' };
const NAV_BG = { light: '#ffffff', dark: '#202122' };

function normalize(theme) {
  return theme === 'dark' ? 'dark' : 'light';
}

function getTheme() {
  let saved = '';
  try {
    saved = wx.getStorageSync(STORAGE_KEY) || '';
  } catch (e) {
    saved = '';
  }
  return normalize(saved);
}

function setTheme(theme) {
  const next = normalize(theme);
  try {
    wx.setStorageSync(STORAGE_KEY, next);
  } catch (e) {
    // 缓存不可用时仍切换当前页主题
  }
  return next;
}

function applySystemTheme(theme) {
  const next = normalize(theme);
  const isDark = next === 'dark';
  try {
    if (wx.setBackgroundColor) {
      wx.setBackgroundColor({
        backgroundColor: BG[next],
        backgroundColorTop: BG[next],
        backgroundColorBottom: BG[next],
        fail() {}
      });
    }
    if (wx.setBackgroundTextStyle) {
      wx.setBackgroundTextStyle({
        textStyle: isDark ? 'light' : 'dark',
        fail() {}
      });
    }
  } catch (e) {
    // 基础库不支持时忽略
  }
  try {
    if (wx.setNavigationBarColor) {
      wx.setNavigationBarColor({
        frontColor: isDark ? '#ffffff' : '#000000',
        backgroundColor: NAV_BG[next],
        animation: { duration: 0 },
        fail() {}
      });
    }
  } catch (e) {
    // 自定义顶栏下只影响状态栏文字色，失败不影响页面
  }
}

module.exports = {
  getTheme,
  setTheme,
  applySystemTheme
};
