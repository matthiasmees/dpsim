#!/bin/bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${DPSIM_GUI_BUILD_DIR:-${repo_root}/build-macos-gui}"
package_dir="${DPSIM_GUI_PACKAGE_DIR:-${repo_root}/dist}"
stage_dir="${DPSIM_GUI_STAGE_DIR:-${build_dir}/macos-dmg-root}"
install_dir="${DPSIM_GUI_INSTALL_DIR:-${build_dir}/macos-install}"
build_jobs="${DPSIM_GUI_BUILD_JOBS:-2}"

if ! command -v brew >/dev/null 2>&1; then
	cat >&2 <<'EOF'
Homebrew is required to prepare the macOS GUI build dependencies.
Install Homebrew from https://brew.sh/ and run this script again.
EOF
	exit 1
fi

brew install cmake fmt graphviz qt spdlog

developer_dir="$(xcode-select -p)"
if [[ -d "${developer_dir}/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk" ]]; then
	macos_sdk="${developer_dir}/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
else
	macos_sdk="$(xcrun --sdk macosx --show-sdk-path)"
fi

cmake -S "${repo_root}" -B "${build_dir}" \
	-DCMAKE_OSX_SYSROOT="${macos_sdk}" \
	-DCMAKE_PREFIX_PATH="$(brew --prefix)" \
	-DDPSIM_BUILD_GUI=ON \
	-DDPSIM_GUI_BUNDLE_SHARED_DPSIM=ON \
	-DDPSIM_GUI_ENABLE_QML_TESTS=ON \
	-DDPSIM_BUILD_DOC=OFF \
	-DDPSIM_BUILD_EXAMPLES=ON \
	-DFETCH_GRID_DATA=OFF \
	-DFETCH_EIGEN=ON \
	-DWITH_SUNDIALS=OFF

cmake --build "${build_dir}" --target dpsim-gui dpsim-cxx-examples \
	--parallel "${build_jobs}"

cmake --install "${build_dir}" \
	--prefix "${install_dir}" \
	--component DPsimGUI

mkdir -p "${stage_dir}" "${package_dir}"
ditto "${install_dir}/dpsim-gui.app" "${stage_dir}/dpsim-gui.app"
if [[ -L "${stage_dir}/Applications" ]]; then
	ln -sfn /Applications "${stage_dir}/Applications"
else
	ln -s /Applications "${stage_dir}/Applications"
fi

hdiutil create \
	-volname "DPsim Power System Studio" \
	-srcfolder "${stage_dir}" \
	-ov \
	-format UDZO \
	"${package_dir}/DPsim-Power-System-Studio-macOS.dmg"

printf 'Created %s\n' "${package_dir}/DPsim-Power-System-Studio-macOS.dmg"
