# Pinned browser dependencies

- esptool-js 0.7.0: unmodified npm `bundle.js`, Apache-2.0.
  https://github.com/espressif/esptool-js/tree/v0.7.0
  Includes pako (MIT / Zlib) and atob-lite (MIT); bundled license comments retained.
- spark-md5 3.0.2: unmodified npm `spark-md5.min.js`, MIT.
  https://github.com/satazor/js-spark-md5

Both npm tarballs were checked against their registry SHA-512 integrity before
extracting. The installer serves dependencies locally, with no CDN runtime imports.
