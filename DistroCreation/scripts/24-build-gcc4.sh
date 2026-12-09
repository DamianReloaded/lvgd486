#!/bin/sh

# ============================================================
# LVGD486 - Build GCC 4.0.2
#
# Bootstrap compiler: GCC 3.3
# Default distro compiler: GCC 4.0.2
#
# Build configuration:
#   - Target architecture: i486
#   - Languages: C, C++
#   - Static host executables
#   - No shared runtime libraries
#
# Installation is performed separately by the staging installer.
# ============================================================

set -e

# ============================================================
# Logging
# ============================================================

LOG_DIR="/home/user/scripts"
LOG_FILE="${LOG_DIR}/log.txt"
LOG_PIPE="${LOG_DIR}/log.pipe"

mkdir -p "$LOG_DIR" || exit 1
rm -f "$LOG_PIPE"
mkfifo "$LOG_PIPE" || exit 1

tee "$LOG_FILE" < "$LOG_PIPE" &
TEE_PID=$!

exec > "$LOG_PIPE" 2>&1

cleanup()
{
    exec 1>&- 2>&-
    wait "$TEE_PID"
    rm -f "$LOG_PIPE"
}

trap cleanup EXIT

echo "LVGD486 - GCC 4.0.2 build started"
echo "Log: ${LOG_FILE}"
echo

# ============================================================
# Constants
# ============================================================

SOURCES_DIR="/home/user/sources"
SOURCE_DIR="${SOURCES_DIR}/gcc-4.0.2"
BUILD_DIR="${SOURCES_DIR}/build/gcc-4.0.2"

INSTALL_PREFIX="/usr"

BOOTSTRAP_CC="/usr/bin/gcc-3.3"
BOOTSTRAP_CXX="/usr/bin/g++-3.3"

MAKE_EXECUTABLE="/usr/local/bin/make"
MAKE_VERSION_REQUIRED="3.81"

GCC_VERSION="4.0.2"
BOOTSTRAP_GCC_VERSION="3.3"

CONFIGURE_SCRIPT="${SOURCE_DIR}/configure"

LDFLAGS="-static"

# Set CLEAN_BUILD=1 to discard the existing build directory.
CLEAN_BUILD="${CLEAN_BUILD:-1}"

# ============================================================
# Error handling
# ============================================================

fail()
{
    echo
    echo "ERROR: $*"
    echo "Build stopped. Log: ${LOG_FILE}"
    exit 1
}

run()
{
    echo "RUN: $*"
    "$@" || fail "Command failed: $*"
}

# ============================================================
# Verify environment
# ============================================================

[ "$(id -u)" -eq 0 ] ||
    fail "Run this script as root."

[ -x "$BOOTSTRAP_CC" ] ||
    fail "Bootstrap C compiler not found: $BOOTSTRAP_CC"

[ -x "$BOOTSTRAP_CXX" ] ||
    fail "Bootstrap C++ compiler not found: $BOOTSTRAP_CXX"

[ -x "$MAKE_EXECUTABLE" ] ||
    fail "GNU Make not found at $MAKE_EXECUTABLE."

[ -x "$CONFIGURE_SCRIPT" ] ||
    fail "GCC configure script not found: $CONFIGURE_SCRIPT"

[ -f "$SOURCE_DIR/gcc/Makefile.in" ] ||
    fail "GCC source tree appears incomplete: $SOURCE_DIR"

ACTUAL_MAKE_VERSION=$(
    "$MAKE_EXECUTABLE" --version | sed -n '1s/.* //p'
)

[ "$ACTUAL_MAKE_VERSION" = "$MAKE_VERSION_REQUIRED" ] ||
    fail "Expected GNU Make $MAKE_VERSION_REQUIRED, found $ACTUAL_MAKE_VERSION."

ACTUAL_BOOTSTRAP_CC_VERSION=$("$BOOTSTRAP_CC" -dumpversion)

case "$ACTUAL_BOOTSTRAP_CC_VERSION" in
    3.3|3.3.*)
        ;;
    *)
        fail "Expected GCC $BOOTSTRAP_GCC_VERSION, found $ACTUAL_BOOTSTRAP_CC_VERSION."
        ;;
esac

ACTUAL_BOOTSTRAP_CXX_VERSION=$("$BOOTSTRAP_CXX" -dumpversion)

case "$ACTUAL_BOOTSTRAP_CXX_VERSION" in
    3.3|3.3.*)
        ;;
    *)
        fail "Expected G++ $BOOTSTRAP_GCC_VERSION, found $ACTUAL_BOOTSTRAP_CXX_VERSION."
        ;;
esac

echo "Bootstrap C compiler:"
"$BOOTSTRAP_CC" --version | head -n 1

echo "Bootstrap C++ compiler:"
"$BOOTSTRAP_CXX" --version | head -n 1

echo
echo "GNU Make: $ACTUAL_MAKE_VERSION"
echo "Static linker flags: $LDFLAGS"

# ============================================================
# Clean host environment
# ============================================================

unset LIBRARY_PATH
unset CPATH
unset C_INCLUDE_PATH
unset CPLUS_INCLUDE_PATH
unset PKG_CONFIG_PATH
unset CFLAGS
unset CXXFLAGS
unset CPPFLAGS
unset LD_LIBRARY_PATH

export LDFLAGS

# ============================================================
# Prepare build directory
# ============================================================

echo
echo "============================================================"
echo "Preparing GCC ${GCC_VERSION} build"
echo "============================================================"

[ "$BUILD_DIR" = "${SOURCES_DIR}/build/gcc-${GCC_VERSION}" ] ||
    fail "Unexpected build directory path: $BUILD_DIR"

case "$CLEAN_BUILD" in
    1)
        if [ -d "$BUILD_DIR" ]; then
            echo "Removing previous build directory:"
            echo "$BUILD_DIR"
            run rm -rf "$BUILD_DIR"
        fi
        ;;
    0)
        echo "Keeping existing build directory."
        ;;
    *)
        fail "CLEAN_BUILD must be 0 or 1."
        ;;
esac

run mkdir -p "$BUILD_DIR"

cd "$BUILD_DIR" ||
    fail "Cannot enter build directory: $BUILD_DIR"

# ============================================================
# Configure GCC 4.0.2
# ============================================================

echo
echo "============================================================"
echo "Configuring GCC ${GCC_VERSION}"
echo "============================================================"

echo "Bootstrap C compiler:   $BOOTSTRAP_CC"
echo "Bootstrap C++ compiler: $BOOTSTRAP_CXX"
echo "Installation prefix:    $INSTALL_PREFIX"
echo "Target architecture:    i486"
echo "Languages:               C, C++"
echo "Linker flags:            $LDFLAGS"

CC="$BOOTSTRAP_CC" \
CXX="$BOOTSTRAP_CXX" \
LDFLAGS="$LDFLAGS" \
"$CONFIGURE_SCRIPT" \
    --prefix="$INSTALL_PREFIX" \
    --enable-languages=c,c++ \
    --disable-nls \
    --disable-multilib \
    --disable-shared \
    --with-arch=i486 \
    --with-tune=i486 ||
    fail "GCC configuration failed."

# ============================================================
# Configure host subdirectories
# ============================================================

echo
echo "============================================================"
echo "Configuring GCC host subdirectories"
echo "============================================================"

run "$MAKE_EXECUTABLE" LDFLAGS="$LDFLAGS" configure-host

# ============================================================
# Build GCC 4.0.2
# ============================================================

echo
echo "============================================================"
echo "Building GCC ${GCC_VERSION}"
echo "============================================================"

echo "Enforcing static linking with: $LDFLAGS"

run "$MAKE_EXECUTABLE" -j1 LDFLAGS="$LDFLAGS"

# ============================================================
# Verify build outputs
# ============================================================

echo
echo "============================================================"
echo "Verifying GCC build outputs"
echo "============================================================"

GCC_BUILD_EXECUTABLE="${BUILD_DIR}/gcc/xgcc"

[ -x "$GCC_BUILD_EXECUTABLE" ] ||
    fail "GCC build executable not found: $GCC_BUILD_EXECUTABLE"

echo "GCC build executable:"
ls -l "$GCC_BUILD_EXECUTABLE"

"$GCC_BUILD_EXECUTABLE" --version ||
    fail "Built GCC executable failed to run."

# ============================================================
# Verify static linking
# ============================================================

echo
echo "============================================================"
echo "Verifying static linking"
echo "============================================================"

if readelf -l "$GCC_BUILD_EXECUTABLE" | grep -q INTERP; then
    fail "GCC xgcc is dynamically linked."
fi

echo "Static executable verified: $GCC_BUILD_EXECUTABLE"

echo
echo "Checking runtime dependencies:"

ldd "$GCC_BUILD_EXECUTABLE" || true

# ============================================================
# Installation instructions
# ============================================================

echo
echo "============================================================"
echo "GCC ${GCC_VERSION} build completed"
echo "============================================================"

echo "GCC was built successfully."
echo
echo "Configured installation prefix:"
echo "  $INSTALL_PREFIX"
echo
echo "Static linking:"
echo "  Enabled"
echo
echo "Shared runtime libraries:"
echo "  Disabled"
echo
echo "This script does not install GCC into the host system."
echo
echo "Install into the distro staging tree using:"
echo
echo "  cd $BUILD_DIR"
echo "  $MAKE_EXECUTABLE install DESTDIR=/home/user/distrodev"
echo
echo "Expected staged compiler paths:"
echo "  /home/user/distrodev/usr/bin/gcc"
echo "  /home/user/distrodev/usr/bin/g++"
echo
echo "GCC 5.4.0 should remain a separate additional toolchain at:"
echo "  /home/user/distrodev/usr/local/gcc-5.4.0"
echo
echo "Log: ${LOG_FILE}"

exit 0