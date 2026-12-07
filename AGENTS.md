# Project instructions

- Work directly on `main` and push tested milestone snapshots to
  `https://github.com/rabfulton/Art-of-Life`. The user explicitly prefers this
  workflow for the experimental project; feature branches/PRs are unnecessary.

- Use the user's real NVIDIA GPU for GPU simulation/rendering validation. The
  desktop currently has an RTX 3060 Ti. Verify the selected device; reporting only
  the Vulkan backend is insufficient.
- The ordinary command sandbox may hide GPU devices. When this happens, run
  relevant hardware checks and project GPU tests outside that sandbox using the
  available permission mechanism. The user has explicitly requested native
  hardware access and validation; do not settle for software Vulkan as evidence
  that the application works on their GPU.
- Do not set a software `VK_DRIVER_FILES` override for normal development tests.
  Software Vulkan is an optional CI/portability check only, and must be labelled
  separately from native GPU results.
- CPU-only build/model tests can run in the ordinary sandbox. Keep test artifacts
  in this workspace or /tmp. Use headless hardware tests when a desktop window is
  unnecessary; validate native interaction when changing window/input behaviour.
- Profile interactive performance with an optimized Release/RelWithDebInfo build
  and `--profile --frames N`, including hover and the reported population/window
  size. A fast headless simulation alone does not validate desktop frame rate.
  Distinguish CPU command/inspection time and presentation wait from GPU time.
- Ecosystem population changes: also profile a developed world with `--warmup`
  rather than relying only on initial-state FPS. Validate population/ancestry,
  capacity-safe allocation, resource budgets, and mutation/growth controls.
