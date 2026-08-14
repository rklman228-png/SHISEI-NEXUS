# LiveContainer target

This tree is self-contained and pinned to the original menu base commit
`4dc0286ec5aaee7cbcd1209c86fc9842e4c54812`.

Output target: raw arm64 `SO2ESP.dylib` for iOS 15+.
There is no rootless `/var/jb` package scheme and no Substrate dependency.

The Standoff-specific layer is in `Esp/SO2ESP.mm`.
The menu is visible after initial load. Double-tap with three fingers to show it;
double-tap with two fingers to hide it.
