# Changelog

## [1.0.0](https://github.com/mpaland/svgin/compare/v0.1.0...v1.0.0) (2026-12-01)


### Features

* **config:** add the icon profile and switches for shapes, transform, conditional processing, units and aspect ratio ([c3b3f7e](https://github.com/mpaland/svgin/commit/c3b3f7e6fc0ae7bf3802696d41e1be378ebafc0a))
* **core:** add fixed point and CORDIC functions ([ea40e64](https://github.com/mpaland/svgin/commit/ea40e64ea15c7abdba1709cf2d9d360b7a7064b7))
* **micro:** add micro profile, a renderer for filled paths in 4 to 5 KB ([416476e](https://github.com/mpaland/svgin/commit/416476e8b48fa3f2dbb7e83801f9dbce3c964dd6))
* **output:** add native shapes, box fast path and config template ([bc463aa](https://github.com/mpaland/svgin/commit/bc463aab0f44980f3f58225b01c3ccd1dd2ef94c))
* **parse:** add XML tokenizer and value parsers ([66ebc8b](https://github.com/mpaland/svgin/commit/66ebc8b57c4ca1bf33804248d7f5c05f05361eb5))
* **raster:** add banded coverage rasterizer ([ff50fb0](https://github.com/mpaland/svgin/commit/ff50fb0633e0158ecb256b1829ad0ed3262af968))
* **render:** add document renderer with gradients, use, switch and limits ([b24aabf](https://github.com/mpaland/svgin/commit/b24aabfe462b7f8c3a09f8ceb093748c2cd856ce))
* **stroke:** add streaming stroker and dasher ([b97d76b](https://github.com/mpaland/svgin/commit/b97d76b60057fa6809326e75c91133ca4cc1783b))
* **trace:** add transformation matrix and geometry tracer for fills ([c66760a](https://github.com/mpaland/svgin/commit/c66760a683a20bff6d0267e97e8c54b81a276d77))


### Bug Fixes

* **render:** keep box coordinates and stroke normals inside of their range ([e261994](https://github.com/mpaland/svgin/commit/e261994c04e6050b07f5bc0161b49dfe642ae173))
* **render:** resolve currentColor at the element, give paint servers their own context, drop invalid point lists ([5173e43](https://github.com/mpaland/svgin/commit/5173e43ec360e526fee3afa576e85f85ea96df2f))


### Refactoring

* group the larger functions in structs to keep them out of line ([69408ff](https://github.com/mpaland/svgin/commit/69408ffb8bbaa4d89d133da632959bfa4567e443))


### Build System

* add project scaffold, test harness and feature documentation ([2d4e632](https://github.com/mpaland/svgin/commit/2d4e6328e643581f5e0867024a6f1be4df3fb88c))


### Documentation

* add readme, design and conformance documentation ([b87791b](https://github.com/mpaland/svgin/commit/b87791b44e976d49a78d65253c88da6c08a7daa8))
* **readme:** add comparison with other svg libraries ([74b2335](https://github.com/mpaland/svgin/commit/74b2335ffc604346a774ac006f31f5a85201458f))
* **readme:** name the library svgin and add badges ([b353c5b](https://github.com/mpaland/svgin/commit/b353c5bf941b54ec32227fd335afe3057811f2d2))


### Miscellaneous

* **release:** First version ([5111fd2](https://github.com/mpaland/svgin/commit/5111fd2e0231abde7cc689f05e74b9978738aed1))
