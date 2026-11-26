# RubDuck sur Zynthian

Une seule instance LV2 JUCE, comme OB-Xd. Les encodeurs et la fenêtre
X11 (VNC `:1`, noVNC port 6081) pilotent les mêmes paramètres.

URI : `https://github.com/00GhostRadio/rubberduck-revival-lv2#rubduck`

Le bundle s’installe dans `/zynthian/zynthian-plugins/lv2/RubDuck.lv2`.
L’ancien bundle headless `rubduck.lv2` ne doit pas rester à côté : deux
URI identiques, et Zynthian charge la mauvaise.

## Compiler

4 cœurs, environ 4 Go de RAM : swap 2 Go et `-j1`. Un `-j2` complet gèle le Pi.

```sh
sudo fallocate -l 2G /swapfile
sudo chmod 600 /swapfile && sudo mkswap /swapfile && sudo swapon /swapfile

sudo apt-get install -y \
  build-essential cmake git pkg-config python3 \
  libx11-dev libxinerama-dev libxrandr-dev libxcursor-dev libxcomposite-dev \
  libfreetype-dev libfontconfig1-dev libgl1-mesa-dev \
  libasound2-dev libjack-jackd2-dev ladspa-sdk

cmake -S . -B build-ui \
  -DCMAKE_BUILD_TYPE=Release \
  -DRD_BUILD_PLUGIN=ON \
  -DRD_BUILD_JUCE_LV2=ON \
  -DRD_BUILD_VST3=OFF \
  -DRD_BUILD_TOOLS=OFF \
  -DRD_INSTALL_PLUGINS=OFF
cmake --build build-ui -j1 --target RubberDuckRevival_LV2
```

Ne pas compiler `RubberDuckPluginTests` sur le Pi.

La cible LV2 lance `lv2/organize_zynthian_params.py` : il range les
paramètres en pages de 4 encodeurs (Master, Filter, Filter v2, Envelope,
Oscillators, Delay, Distortion, Sequencer, Range). Filter v2 et
Oscillators dépassent d’un contrôle, qui passe sur la page suivante.

```sh
sudo rm -rf /zynthian/zynthian-plugins/lv2/rubduck.lv2
sudo cp -a build-ui/plugin/RubberDuckRevival_artefacts/Release/LV2/RubDuck.lv2 \
  /zynthian/zynthian-plugins/lv2/
```

Dans `/zynthian/config/engine_config.json`, l’entrée `JV/RubDuck` doit
avoir `"UI": "X11UI"` et l’URL ci-dessus. Puis :

```sh
sudo systemctl restart zynthian
```

Ouvrir l’interface native comme pour OB-Xd. La fenêtre est sur
`https://zynthian.local:6081/vnc.html` (`DISPLAY=:1`). L’écran tactile
reste sur `:0`.

## Boutons continus

Zynthian ignore les flottants LV2 « patch » tant que `zyngine/zynthian_lv2.py`
n’écrit pas le champ `drawbar`. Seules les listes restent (Engine, Source,
Mod, Tweak, Tweet, formes d’onde…). Le correctif :

```sh
sudo python3 scripts/zynthian/patch-drawbar.py
sudo systemctl restart zynthian
```

À relancer après une mise à jour Zynthian : elle réécrit ce fichier.
Rouvrir la chaîne pour recharger les contrôleurs.

## Pages

| Page | Encodeurs |
|---|---|
| Master | Volume, Engine, Source, Pattern |
| Filter | Cut Off, Resonance, Modulation |
| Filter v2 | Squelch, Drive, Mod, Tweak — puis Tweet |
| Envelope | Attack, Decay, Accent |
| Oscillators | Osc 1, Osc 2, Mix, Tune — puis Osc2 x2 |
| Delay | Dly Time, Dly Gain, Feedback |
| Distortion | Dist Gain, Dist Drive |
| Sequencer | Play Mode, Change, 32 steps |
| Range | Range From, Range To (0–F, moteur v1, lecture séquence) |

Squelch, Drive, Mod, Tweak et Tweet ne servent qu’en v2. Range ne sert
qu’en v1, source Patterns, mode autre que Single. Le tempo est celui
de Zynthian. Pattern est un nombre 1–16.

## Standalone

`scripts/zynthian/rubduck-standalone.sh` lance l’application JUCE sur
`DISPLAY=:1`. Ce processus ne partage pas son état avec le plugin LV2.
Le chemin qui reste aligné avec les encodeurs est le LV2 JUCE ci-dessus.
