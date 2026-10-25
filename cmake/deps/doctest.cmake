# v2.5.3. The tests bring their own main (tests/Main.cpp), so the static
# library with doctest's main isn't built.
CPMAddPackage(
	NAME doctest
	URL https://github.com/doctest/doctest/archive/2d0a9359a60c51affe2a9bebb1be1dca47868151.tar.gz
	URL_HASH SHA256=e64542c4ea68e9f381ccf6eae924cfdd652567c87c142d76fe92644fb4608149
	OPTIONS
		"DOCTEST_WITH_MAIN_IN_STATIC_LIB OFF"
		"DOCTEST_NO_INSTALL ON")
