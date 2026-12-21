# compilecheck

Stand-in headers for the parts of CommonLibSSE-NG / SKSE / Windows that the plugin uses, so the
game-side code (src/*.cpp, src/engine, src/features) can be syntax-checked with g++ on any machine:

    tools/compilecheck/check.sh

It catches our own mistakes (missing functions, wrong names, wrong arguments between our files).
It does NOT prove the code matches the real CommonLib: the signatures here were copied from
CommonLib v20 headers by hand. When the plugin starts using a new CommonLib API, add it here with
the same signature as the real header.
