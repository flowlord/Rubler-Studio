# Rubler Studio 2

Application Windows x64 et effet VST3 pour transformer une voix monophonique en notes MIDI. Version de test indépendante développée pour Solaryn. Le code et les profils de la première version restent séparés.

## Installation Windows

1. Ferme Rubler et FL Studio. Télécharge [les sources de la branche rubler-studio-2](https://github.com/flowlord/Rubler-Studio/archive/refs/heads/rubler-studio-2.zip) et extrais tout le ZIP dans un dossier court.
2. Double-clique sur **INSTALLER.bat** depuis le dossier extrait. Garde la fenêtre ouverte. À partir des sources, il cherche Visual Studio avec MSVC x64 et CMake, puis tente d'installer les Build Tools C++ 2022 avec WinGet si nécessaire. Windows peut demander une validation. Si WinGet est indisponible, installe Développement Desktop en C++, le SDK Windows et les outils CMake dans Visual Studio Installer.
3. Le script utilise Ninja, CMake 3.24 ou plus récent et un dossier x64 distinct. Internet est nécessaire pour récupérer JUCE à la première compilation. Les tests doivent passer avant la copie. Si tu as téléchargé le paquet déjà compilé dans [GitHub Actions](https://github.com/flowlord/Rubler-Studio/actions/workflows/windows.yml), le même BAT installe directement les fichiers testés.
4. Rubler démarre. Branche un casque, sélectionne le micro et les sorties dans **Devices**. Clique sur **Test note**, puis chante un son continu. Le bouton teste le synthétiseur indépendamment du micro.

L'application est dans %LOCALAPPDATA%\Programs\Rubler Studio 2 avec un raccourci dans Démarrer. Le plugin est dans %LOCALAPPDATA%\Programs\Common\VST3. Le cache de compilation est dans %LOCALAPPDATA%\Solaryn\RublerBuild2. Pour désinstaller, retire uniquement le dossier du programme, le sous-dossier Rubler Studio 2.vst3 et le raccourci. Les profils autonomes sont dans %APPDATA%\Rubler Studio 2.

## Premier essai dans FL Studio

Ferme l'application autonome pour libérer le micro. Dans Options > Manage plugins, lance Find installed plugins. Si besoin, ajoute le chemin VST3 utilisateur ci-dessus via le navigateur de dossiers ou copie le dossier Rubler Studio 2.vst3 entier dans C:\Program Files\Common Files\VST3 avec les droits nécessaires, puis relance la détection.

1. Appuie sur F9. Choisis un insert libre, par exemple Insert 5. Sélectionne ton entrée micro mono en haut à droite du mixeur.
2. Dans Slot 1, sélectionne **Rubler Studio 2**. Laisse Pitch et Audio actifs. Test note doit produire un son sur cet insert. Maintiens le volume bas. Le retour direct de la voix est coupé dans Rubler.
3. Chante. Si MIC reste vide, vérifie l'entrée dans FL et le choix Left, Right ou Mix dans Assign. Si MIC bouge sans note, reste silencieux et clique sur Measure room noise. Vérifie les limites Low note et High note.
4. Pour une gamme de Do majeur, règle Key sur C, Major, et Stickiness à 60. Une stabilité élevée ralentit les changements de note. Pour une mélodie libre, choisis Chromatic. Des glissés ou un vibrato marqué peuvent ajouter des notes.
5. Pour Surge XT, utilise **Load VST3** en bas et sélectionne ton instrument installé. Charge uniquement un plugin de confiance. Edit ouvre le synthé, X revient au son interne. Aucune liaison de ports MIDI n'est requise pour cette écoute. L'instrument externe doit être resélectionné après réouverture pour rappeler son état.
6. Pour récupérer les notes, ouvre **Capture**, clique sur Record new take, chante et clique sur Stop. Glisse le piano roll vers ta station ou utilise Save MIDI. Exporte avant de fermer ou de démarrer une nouvelle prise. Follow DAW démarre une nouvelle prise à la lecture.

La sortie MIDI directe dépend de la station. Pour un autre VST dans FL, choisis le même numéro libre dans Output port de Rubler et Input port du synthé. Désactive Audio pour éviter de doubler le son interne. En autonome, Devices permet de choisir une sortie MIDI existante. Rubler ne crée pas de port virtuel.

## Fonctions et limites

- Play et Train proposent huit sons à entraîner. Répète chaque percussion isolément au moins cinq fois puis arrête l'apprentissage. Les exemples enregistrent des caractéristiques spectrales locales.
- Key propose des tonalités majeures ou mineures selon la durée des notes chantées. La roue permet de construire une gamme personnelle.
- Chords gère les intervalles personnalisés par note, inversions et canaux séparés. Pour les triades diatoniques, choisis une gamme majeure ou mineure.
- Assign propose des estimations spectrales de voyelles et une enveloppe vers les contrôleurs MIDI. Fais correspondre la plage de pitch bend du synthé à celle du plugin.
- Les voix superposées, les enceintes qui repassent dans le micro et l'accompagnement musical peuvent perturber le suivi. Utilise Panic pour relâcher les notes. Les résultats varient selon le micro et le tampon audio.
- La compatibilité avec FL Studio, Shadow PC et les instruments tiers doit être vérifiée sur machine. Les tests automatisés ne garantissent pas une reproduction exacte de Dubler 2.

## Validation

Le test engine couvre 66 combinaisons de note et fréquence, le silence, le bruit, les accords, les canaux, les déclencheurs, les CC et le pitch bend. Le test studio charge le vrai VST3 dans un hôte JUCE, injecte des harmoniques et du vibrato, contrôle chaque Note On et Note Off, la présence de son sur le canal droit, l'export .mid et les profils.

Test facultatif du chant réel avec [la gamme du tutoriel SPICE de TensorFlow](https://storage.googleapis.com/download.tensorflow.org/data/c-scale-metronome.wav), non incluse. Le SHA-256 du WAV est 19e4f28f66c411d8c4268453114e8d7b2050bf8e8cc18ed7c9ad84b9b27ec612. Convertir avec FFmpeg en mono 48 kHz f32le, puis passer le chemin absolu du fichier brut à CMake via RUBLER_SCALE_RECORDING. Le test sung_scale exige la séquence 48, 50, 52, 53, 55, 57, 59, 60 avec relâchement de chaque note en Do majeur, stabilité 60. Cet exemple a servi au réglage, il ne mesure pas la précision générale du logiciel.

## Licence

Le code original du dépôt conserve sa [licence Apache 2.0](LICENSE). La compilation intègre [JUCE 8.0.18-security](https://github.com/juce-framework/JUCE/blob/8.0.18-security/LICENSE.md). Pour la distribution de l'ensemble, respecter les conditions AGPLv3 de JUCE ou disposer d'une licence commerciale adaptée. [Sources de cette branche](https://github.com/flowlord/Rubler-Studio/tree/rubler-studio-2). Rubler ne fournit aucun instrument tiers et n'est pas affilié à Vochlea.
