#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
sdk_path="${ANDROID_HOME:-$HOME/Android/Sdk}"
mkdir -p build/touch/classes
"${JAVA_HOME:-/usr/lib/jvm/java-21-openjdk-amd64}/bin/javac" --release 17 \
  -cp "$sdk_path/platforms/android-36/android.jar" -d build/touch/classes tests/android/TouchDriver.java
"$sdk_path/build-tools/36.0.0/d8" --lib "$sdk_path/platforms/android-36/android.jar" \
  --min-api 26 --output build/touch/touch-driver.jar build/touch/classes/org/ovirix/test/TouchDriver.class
