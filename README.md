# VintageVerb Clone (VST3)

A C++ / JUCE 8 VST3 reverb plugin inspired by Valhalla VintageVerb, configured to compile automatically in the cloud via **GitHub Actions** (no local compiler required).

## How to Build Using GitHub Actions
1. Create a new repository on GitHub.
2. Upload all files from this archive (including the `.github/workflows/build.yml` file) to the root of the repository.
3. Click the **Actions** tab in your GitHub repository.
4. Wait ~3–5 minutes for the **Build VST3 Plugin** workflow to finish compiling for both Windows and macOS.
5. Click the completed workflow run and scroll down to **Artifacts** to download:
   - `VintageVerbClone-Windows-VST3`
   - `VintageVerbClone-macOS-VST3`

## Installing the `.vst3`
- **Windows:** Extract `VintageVerb Clone.vst3` into `C:\Program Files\Common Files\VST3\`
- **macOS:** Extract `VintageVerb Clone.vst3` into `/Library/Audio/Plug-Ins/VST3/`
