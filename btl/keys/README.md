# Firmware keys

The BLE bootloader in `btl/src` currently verifies **SHA-256** of the
application image, not ECDSA. These P-256 files are unused by the
bootloader; they remain for a future signed package on the Ubuntu server.

```
imgtool keygen -k root-ec-p256.pem -t ecdsa-p256
imgtool getpub -k root-ec-p256.pem -o root-ec-p256-pub.pem
```

`root-ec-p256.pem` is gitignored. Production keys must not live in the
web-serving directory.
