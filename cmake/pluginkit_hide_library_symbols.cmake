# ============================================================================
# 插件库符号隐藏辅助
#
# 每个插件库必须隐藏内部符号（getLocalRegistry 等），保证：
#   1. 每个 DSO 持有独立注册表实例（POSIX 依赖 -fvisibility=hidden）
#   2. 插件内部符号不污染宿主全局符号空间
# 仅注册表访问函数通过 PLUGINKIT_PLUGIN_EXPORT 显式导出。
# ============================================================================

function(pluginkit_hide_library_symbols target)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "pluginkit_hide_library_symbols: 目标不存在: ${target}")
  endif()
  set_target_properties(${target} PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
endfunction()
