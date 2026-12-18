Dux Modular Shell (DMS, formerly DankMaterialShell) handles dynamic theming on `niri` using `matugen` and its custom `dank16` palette generator. Themes automatically regenerate on wallpaper changes and theme switches.

### 1. Key File Locations

* **DMS settings & custom theme path:** `~/.config/dms/settings.json` or `~/.config/dms/config.d/*.json`
* **Custom Matugen templates config:** `~/.config/matugen/config.toml`
* **Drop-in template config fragments:** `~/.config/matugen/dms/configs/*.toml` (loaded automatically by DMS's `buildMergedConfig`)
* **Generated built-in app theme files:**
* GTK 3: `~/.config/gtk-3.0/dank-colors.css`
* GTK 4: `~/.config/gtk-4.0/dank-colors.css`
* Qt5ct / Qt6ct: `~/.config/qt5ct/colors/matugen.conf` and `~/.config/qt6ct/colors/matugen.conf`
* QtEngine: `~/.config/qtengine/config.json` (when `QT_QPA_PLATFORMTHEME=qtengine`)


* **Niri config:** `~/.config/niri/config.kdl`

---

### 2. Hooking Up Custom Applications

To theme an unsupported or custom application dynamically, register a custom Matugen template so DMS executes it alongside its built-in templates.

1. **Create a template file** (e.g., `~/.config/matugen/templates/myapp.conf`) using standard Matugen color tokens (like `{{colors.primary.default.hex}}`, `{{colors.on_surface.default.hex}}`) or DMS's `dank16` ANSI palette tokens.
*Example snippet:*
```ini
background = {{colors.surface.default.hex}}
foreground = {{colors.on_surface.default.hex}}
accent = {{colors.primary.default.hex}}

```


2. **Register the template in `~/.config/matugen/config.toml`** under the `[config]` section. **Absolute paths are required** (relative paths like `./templates/` will fail):
```toml
[config]

[templates.myapp]
input_path = '/home/YOUR_USERNAME/.config/matugen/templates/myapp.conf'
output_path = '/home/YOUR_USERNAME/.config/myapp/colors.conf'
post_hook = 'pkill -SIGUSR1 myapp' # Optional: reload command run on theme change

```


*(Alternatively, place a `.toml` fragment containing only the `[templates.myapp]` block inside `~/.config/matugen/dms/configs/`.)*
3. **Include the generated file** in your application's own configuration file (e.g., `include ~/.config/myapp/colors.conf`).
4. **Trigger regeneration** by switching your wallpaper, changing the theme in **Settings → Theme & Colors**, or running via CLI:
```bash
dms matugen generate --spec dms

```



---

### 3. Defining a Custom JSON Theme (Static Palette)

To override wallpaper extraction with a custom palette that still exports to all DMS/Matugen app templates, create a JSON theme file and point DMS to it in `~/.config/dms/settings.json`:

```json
{
  "currentThemeName": "custom",
  "customThemeFile": "/home/YOUR_USERNAME/.config/dms/mytheme.json"
}

```

Required/supported keys in the JSON include `primary`, `primaryText`, `primaryContainer`, `surface`, `surfaceText`, `surfaceVariant`, `surfaceContainer`, `background`, `error`, `warning`, `info`, and `matugen_type` (defaults to `scheme-tonal-spot`).

---

### 4. Official Documentation

* **Application Theming & Custom Templates:** [duxlabs.dev/docs/dms/application-themes](https://duxlabs.dev/docs/dms/application-themes)
* **Custom JSON Themes:** [duxlabs.dev/docs/dms/custom-themes](https://duxlabs.dev/docs/dms/custom-themes)
* **Advanced Configuration (Env Vars):** [duxlabs.dev/docs/dms/advanced-configuration](https://duxlabs.dev/docs/dms/advanced-configuration)
* **Source Repository:** [github.com/duxlabs-dev/dux-shell](https://github.com/duxlabs-dev/dux-shell)