// 自定义顶栏尺寸：按状态栏与胶囊按钮位置计算高度，右侧给胶囊留出空间
function getNavMetrics() {
  let info = {};
  try {
    info = wx.getWindowInfo ? wx.getWindowInfo() : wx.getSystemInfoSync();
  } catch (e) {
    info = {};
  }
  const statusBarHeight = info.statusBarHeight || 20;
  const windowWidth = info.windowWidth || 375;
  let navHeight = 44;
  let navRight = 104;
  try {
    const rect = wx.getMenuButtonBoundingClientRect();
    if (rect && rect.height && rect.top) {
      const computed = (rect.top - statusBarHeight) * 2 + rect.height;
      if (computed > 0) {
        navHeight = computed;
      }
      navRight = windowWidth - rect.left + 8;
    }
  } catch (e) {
    // 取不到胶囊位置时使用默认高度
  }
  return { statusBarHeight, navHeight, navRight };
}

module.exports = {
  getNavMetrics
};
