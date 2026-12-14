# Optional local transformer

The default build is complete without a neural model. The smart profile adds a second opinion from [Aser01’s Egyptian Arabizi transformer](https://huggingface.co/Aser01/franco-egyptian-arabizi). This project uses the published, quantized CTC model. It does not train or fine-tune that transformer.

## Before downloading

The [pinned demo revision](https://huggingface.co/spaces/Aser01/franco-egyptian-arabizi-demo/tree/2e2beac3d1baf337fdc18c7ade9445aafcbff4e7) supplies `tctc_int8.onnx` (41,365,644 bytes) and `vocab.json`. We could not establish redistribution permission for those assets. Check the publisher’s terms before using them. Keep the downloads, generated vocabulary and compiled helper out of source releases and packages.

The [official ONNX Runtime 1.32.0 wheel](https://pypi.org/project/onnxruntime/1.32.0/) supplies the Linux x86-64 CPU library and its MIT license and third-party notices. The helper uses [C API version 20](https://github.com/microsoft/onnxruntime/blob/v1.20.1/include/onnxruntime/core/session/onnxruntime_c_api.h). No Python wheel is installed or imported. The runtime license is separate from the model.

## Try it locally

On Linux x86-64 with glibc 2.28 or newer, run these commands from the project root.

```bash
./build.sh --smart --fetch
python3 tests/test_worker.py
python3 tests/profiles.py
./setup.py plan
./setup.py install
systemctl --user restart omarchy-fcitx5.service
```

For a first install, also run `./setup.py enable`. Future smart builds use `./build.sh --smart` offline. To return to the light profile, run `./build.sh`, `./setup.py install` and restart Fcitx. This removes the managed model files from the installed profile. Cached downloads remain in `build/model-cache/` until you remove that build directory.

[prepare.py](prepare.py) pins every file and verifies SHA-256 before use. The helper runs on one CPU thread. It receives one normalized Latin word at a time over a local socket, uses greedy CTC decoding and exits after five minutes of inactivity. Fcitx keeps the light ranking if the helper is unavailable, still loading, late or invalid. See [the implementation and measurements](../docs/architecture.md).
