export NDK_ROOT="/e/android/ndk"
export ANDROID_SDK_ROOT="/e/android/sdk"

# Optional: set this when java/keytool are not already on PATH.
export JAVA_HOME="/e/android/jdk-17.0.12"

# Read these values from the installed toolchain; do not guess them.
export SILK_NDK_REVISION=$(grep '^Pkg.Revision' "$NDK_ROOT/source.properties" | cut -d'=' -f2 | tr -d ' ')
export SILK_BUILD_TOOLS_VERSION=$(ls "$ANDROID_SDK_ROOT/build-tools")

echo "NDK_ROOT: $NDK_ROOT"
echo "ANDROID_SDK_ROOT: $ANDROID_SDK_ROOT"
echo "SILK_NDK_REVISION: $SILK_NDK_REVISION"
echo "SILK_BUILD_TOOLS_VERSION: $SILK_BUILD_TOOLS_VERSION"