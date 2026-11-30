#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

OUT=merken_tests
echo "Cleaning previous test artifacts..."
rm -f "$OUT" "${OUT}.exe"

echo "Building $OUT"

mkdir -p obj
rm -f obj/*.o
INC="-IThirdParty/doctest"

compile_cpp() {
	local src=$1
	local obj="obj/$(basename "${src%.cpp}").o"
	echo "$src"
	g++ -std=c++17 -c "$src" $INC -o "$obj"
}

compile_cpp Tests/main.cpp
while IFS= read -r file; do
	compile_cpp "$file"
done < <(find Tests Application -name '*.cpp' ! -name 'main.cpp')
compile_cpp Infrastructure/GoogleCalendar/google_calendar_service.cpp
compile_cpp Infrastructure/GoogleAuth/google_pkce.cpp
compile_cpp Infrastructure/GoogleAuth/google_client_config.cpp
compile_cpp Infrastructure/GoogleAuth/google_auth_service.cpp
compile_cpp Infrastructure/Platform/winsock_loopback_receiver.cpp
compile_cpp Infrastructure/Platform/windows_browser_launcher.cpp
compile_cpp Infrastructure/GeminiApi/gemini_api_service.cpp
compile_cpp Infrastructure/GrokApi/grok_api_service.cpp

echo "Linking..."
win_libs=""
case "$(uname -s)" in
	MINGW*|MSYS*|CYGWIN*)
		win_libs="-lws2_32 -lole32"
		;;
esac
g++ obj/main.o obj/google_calendar_service.o obj/google_pkce.o obj/google_client_config.o obj/google_auth_service.o obj/winsock_loopback_receiver.o obj/windows_browser_launcher.o obj/gemini_api_service.o obj/grok_api_service.o $(find obj \( -name '*_tests.o' -o -name '*_usecase.o' \) | sort) $win_libs -o "$OUT"

echo "Running $OUT"
case "$(uname -s)" in
	MINGW*|MSYS*|CYGWIN*)
		# Windows loads DLLs from the exe directory before PATH. The repo root
		# holds the app runtime, which is not the g++ that linked this binary.
		runtime_dir="$(dirname "$(command -v g++)")"
		run_dir="$(mktemp -d)"
		trap 'rm -rf "$run_dir"' EXIT
		if [[ -f "${OUT}.exe" ]]; then
			cp "${OUT}.exe" "$run_dir/"
			bin="${OUT}.exe"
		else
			cp "$OUT" "$run_dir/"
			bin="$OUT"
		fi
		for dll in libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll; do
			if [[ -f "$runtime_dir/$dll" ]]; then
				cp "$runtime_dir/$dll" "$run_dir/"
			fi
		done
		( cd "$run_dir" && "./$bin" )
		;;
	*)
		"./$OUT"
		;;
esac
