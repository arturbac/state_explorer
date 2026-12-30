# Copyright 2026 Artur Bać
# Distributed under the terms of the MIT License
# Ebuild kept in the repository state_explorer (packaging/gentoo); install-gentoo.sh copies it into the overlay.
# Source: the archive state_explorer-VERSION.tar.gz of the clone, made and placed in DISTDIR by install-gentoo.sh.
# CPM dependencies: archives of the commits of the tags of cmake/dependencies.cmake from their public repositories.

EAPI=8

inherit cmake flag-o-matic toolchain-funcs

# Release build without debug information (NDEBUG: src_configure); the default of cmake.eclass is RelWithDebInfo.
CMAKE_BUILD_TYPE="Release"

# simple_enum v0.9.5, small_vectors v4.0.0, glaze v6.0.1, ut-ext v2.0.1_10
SIMPLE_ENUM_COMMIT="e4d7eae8df7f8d27993b446ce4bb51e3d2a857dd"
SMALL_VECTORS_COMMIT="d1ada69e3d9cd707d959be5135761b878f420f2f"
GLAZE_COMMIT="f6a1977fb43ab144490a5977792de92febdd7495"
UT_EXT_COMMIT="22d3e7091ca178f07d681311ba3fd922b171f049"
CPM_VERSION="0.43.2"

DESCRIPTION="C++23 library that explores all runs of a model and compares it with the real code"
HOMEPAGE="https://github.com/arturbac/state_explorer"
SRC_URI="
	${P}.tar.gz
	fetch+https://github.com/arturbac/simple_enum/archive/${SIMPLE_ENUM_COMMIT}.tar.gz
		-> simple_enum-${SIMPLE_ENUM_COMMIT}.tar.gz
	fetch+https://github.com/arturbac/small_vectors/archive/${SMALL_VECTORS_COMMIT}.tar.gz
		-> small_vectors-${SMALL_VECTORS_COMMIT}.tar.gz
	fetch+https://github.com/stephenberry/glaze/archive/${GLAZE_COMMIT}.tar.gz
		-> glaze-${GLAZE_COMMIT}.tar.gz
	fetch+https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_VERSION}/CPM.cmake
		-> CPM-${CPM_VERSION}.cmake
	test? (
		fetch+https://github.com/arturbac/ut-ext/archive/${UT_EXT_COMMIT}.tar.gz
			-> ut-ext-${UT_EXT_COMMIT}.tar.gz
	)
"

# MIT: this package; BSL-1.0: compiled-in headers of simple_enum
LICENSE="MIT BSL-1.0"
SLOT="0"
KEYWORDS="~amd64"
IUSE="test"
RESTRICT="fetch mirror !test? ( test )"

# The installed headers include Boost, simple_enum, small_vectors and glaze; the last three come from the project that
# uses the library (CPM) or from the system.
RDEPEND=">=dev-libs/boost-1.89.0"
DEPEND="${RDEPEND}"
BDEPEND="
	>=dev-build/cmake-3.28
	>=llvm-core/clang-22
"

pkg_nofetch() {
	einfo "${P}.tar.gz is placed in DISTDIR by packaging/gentoo/install-gentoo.sh of the clone."
}

src_unpack() {
	unpack "${P}.tar.gz" "glaze-${GLAZE_COMMIT}.tar.gz" "simple_enum-${SIMPLE_ENUM_COMMIT}.tar.gz" \
		"small_vectors-${SMALL_VECTORS_COMMIT}.tar.gz"
	use test && unpack "ut-ext-${UT_EXT_COMMIT}.tar.gz"
}

src_configure() {
	# get_cpm.cmake reads CPM.cmake from ${CPM_SOURCE_CACHE}/cpm/ and checks its SHA-256.
	mkdir -p "${T}/cpm/cpm" || die
	cp "${DISTDIR}/CPM-${CPM_VERSION}.cmake" "${T}/cpm/cpm/CPM_${CPM_VERSION}.cmake" || die

	# The project is built and tested with clang (presets); flags not supported by clang are removed.
	if ! tc-is-clang; then
		export CC="${CHOST}-clang" CXX="${CHOST}-clang++"
	fi
	strip-unsupported-flags
	# The static library must hold machine code: LTO objects work only with the same version of the compiler.
	filter-lto
	# cmake of Gentoo adds no flags of the build type: NDEBUG is set here (assert off, also in the headers of the
	# dependencies)
	append-cppflags -DNDEBUG
	local mycmakeargs=(
		-DSTATE_EXPLORER_ENABLE_TESTS=$(usex test)
		-DSTATE_EXPLORER_ENABLE_BENCHMARKS=OFF
		-DCPM_SOURCE_CACHE="${T}/cpm"
		-DCPM_glaze_SOURCE="${WORKDIR}/glaze-${GLAZE_COMMIT}"
		-DCPM_simple_enum_SOURCE="${WORKDIR}/simple_enum-${SIMPLE_ENUM_COMMIT}"
		-DCPM_small_vectors_SOURCE="${WORKDIR}/small_vectors-${SMALL_VECTORS_COMMIT}"
		-DFETCHCONTENT_FULLY_DISCONNECTED=ON
	)
	use test && mycmakeargs+=( -DCPM_ut_SOURCE="${WORKDIR}/ut-ext-${UT_EXT_COMMIT}" )
	cmake_src_configure
}

src_install() {
	# only the component of this package: ut-ext (USE=test) brings its own install rules, which do not belong to it
	DESTDIR="${D}" cmake --install "${BUILD_DIR}" --component state_explorer || die
	dodoc README.md
}
