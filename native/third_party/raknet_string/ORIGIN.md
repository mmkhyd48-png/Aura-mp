# RakNet default English string frequency table

The 256 integer frequencies in aura's bounded decoder are reproduced from the
BSD-licensed Oculus/Facebook RakNet StringCompressor.cpp at commit
1a169895a900c9fc4841c556e16514182b75faf8:
https://github.com/facebookarchive/RakNet/blob/1a169895a900c9fc4841c556e16514182b75faf8/Source/StringCompressor.cpp

The table was compared byte-for-byte as integers to the open.mp release-pinned
legacy RakNet StringCompressor implementation, commit
64d8ddb14d3341436217a9a8815b9511016bb2fa. Its on-wire compressed length is
16-bit, unlike modern RakNet's 32-bit length. The original legacy source was
compiled independently only as a local test-vector oracle; no legacy source
or binary is included here. Aura uses its own bounded C++ decoder and tree.
The frequency table and the BSD license/patent notice are the only imported
materials.
