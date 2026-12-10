# E-03: the single source of the PlayTape version.
# Change it only with scripts/bump-version.ps1 (it also updates the installer and script defaults).
# Included by plugins/playtape-core/CMakeLists.txt and frontend/cmake/os-windows.cmake (obs.rc.in).

set(PLAYTAPE_VERSION_MAJOR 0)
set(PLAYTAPE_VERSION_MINOR 20)
set(PLAYTAPE_VERSION_PATCH 0)
set(PLAYTAPE_VERSION_SUFFIX "alpha.1")

set(PLAYTAPE_VERSION "${PLAYTAPE_VERSION_MAJOR}.${PLAYTAPE_VERSION_MINOR}.${PLAYTAPE_VERSION_PATCH}")
if(PLAYTAPE_VERSION_SUFFIX)
  set(PLAYTAPE_VERSION_FULL "${PLAYTAPE_VERSION}-${PLAYTAPE_VERSION_SUFFIX}")
else()
  set(PLAYTAPE_VERSION_FULL "${PLAYTAPE_VERSION}")
endif()
math(EXPR PLAYTAPE_BUILD_NUMBER "${PLAYTAPE_VERSION_MAJOR} * 10000 + ${PLAYTAPE_VERSION_MINOR} * 100 + ${PLAYTAPE_VERSION_PATCH}")
