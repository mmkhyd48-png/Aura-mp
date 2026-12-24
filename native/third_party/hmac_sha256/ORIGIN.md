# HMAC-SHA-256 implementation

Source: https://github.com/h5p9sl/hmac_sha256/tree/9445307885b86fb997b10f49ada5bee47496950a
License: Unlicense (see LICENSE). SHA-256 implementation credits Tom St Denis and WaterJuice in its source.
Imported hmac_sha256.c/.h and sha256.c/.h. The only source modification is to
hash the concatenated segments by streaming them instead of allocating an
unchecked temporary buffer. No GTA or MTA source or binary was imported.
