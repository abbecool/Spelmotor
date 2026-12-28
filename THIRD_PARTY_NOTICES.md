# Third party notices

This file records the notices for bundled third party material. It is not a
license for motor itself.

## nlohmann/json

`include/nlohmann/json.hpp` is nlohmann/json 3.12.0 by Niels Lohmann. Its
upstream SPDX notice identifies the MIT license. The header also attributes an
included code fragment to Google Abseil under Apache License 2.0.

MIT License

Copyright (c) 2013-2025 Niels Lohmann

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

The upstream notice for the Abseil code fragment is Apache License 2.0. The
full license text is available at
<https://www.apache.org/licenses/LICENSE-2.0>.

## glad generated OpenGL loader

`third_party/glad/` contains generated OpenGL 3.3 core loader code from glad
0.1.36. The glad project identifies generated code as public domain, WTFPL, or
CC0. The bundled Khronos platform header retains its full Khronos permission
and warranty notice at the top of
`third_party/glad/include/KHR/khrplatform.h`.

## Khronos platform header

`third_party/glad/include/KHR/khrplatform.h` includes the Khronos Group
copyright and permissive notice in the source file itself. Keep that notice
with the file in redistributed copies.
