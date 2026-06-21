# NeuroShift AI (مُبدع) 🧠✨

**NeuroShift AI** is an ultra-lightweight, zero-footprint, background typing assistant built purely in C++17. It uses an embedded **60,000-word N-Gram NLP Model** to automatically detect and correct layout mistakes (English/Arabic) in real-time, everywhere, without internet access.

---

## 🌟 Features (Boss Level)
- **Zero Footprint**: The entire application is ~420 KB.
- **Lightning Fast**: O(1) word lookup using advanced Bloom Filters.
- **Offline & Private**: No internet connection required. Your keystrokes never leave your machine.
- **Deep Context Awareness**: 3D Trigram analysis ensures multi-word phrases are seamlessly auto-corrected based on contextual probability, even when English and Arabic are mixed.
- **Stealthy**: Runs completely in the background via the Windows System Tray with a gorgeous custom icon.
- **No CRT Dependency**: Bypasses the C Runtime Library (CRT) for extreme optimization and minimal RAM usage.

## ⚙️ Architecture
NeuroShift is split into two modules:
1. **AI Pipeline (`ai_pipeline/build_model.js`)**: A Node.js builder that fetches pristine 50K Arabic and 10K English word frequency lists, calculates logarithmic cross-language Trigram probabilities, constructs binary Bloom filters, and statically exports them into `dict_data.h`.
2. **Core Engine (`core_engine/main.cpp`)**: A pure Windows API (Win32) executable that hooks raw keyboard input (`RegisterRawInputDevices`) and calculates predictive scores on-the-fly.

## 🚀 How to Build
To build the application yourself, you need `CMake` and `MinGW` (GCC) installed on Windows:

```powershell
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

## 🎮 How to Use & Share
No installation required! 
1. Open the `build` folder.
2. Double-click **`NeuroShift.exe`**.
3. It will quietly run in the system tray. 
4. Start typing! If you accidentally type Arabic using an English layout (e.g. `sghl` instead of `سلام`), NeuroShift will instantly detect the statistical anomaly and seamlessly backspace and correct the text for you.

**To share with friends:**
Simply send them the **`NeuroShift.exe`** file! They do not need to install anything. They just double-click the file and enjoy the magic.

---
*Built with ❤️ for extreme performance.*
