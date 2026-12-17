# Signature des images OTA (sans eFuse)

État : adoptée à partir de la release 40007 (`SIGNED_IMAGES_FROM 40007`).
La CI compile sans clé (`WINDCALM_UNSIGNED_COMPILE_CHECK=1`) ; ce build est
marqué `distributable: false` et refusé par `ha_ota.py`.

Sans signature, l'authenticité d'une OTA repose uniquement sur la fabric Matter :
un administrateur de la fabric (donc quiconque contrôle Home Assistant) peut
distribuer n'importe quelle image compatible, et cette image s'exécute sur un
nœud qui détient la clé réseau Thread du logement. La signature d'application
casse cette chaîne : l'image en cours vérifie la signature RSA-3072 de la
suivante avant `Apply`, avec la clé publique de son propre bloc de signature.

Ce mode utilise `CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT` et
`CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT` (format Secure Boot v2 RSA).
**Aucun eFuse n'est brûlé**, le bootloader n'est pas modifié et une récupération
USB reste possible. Il protège contre un attaquant réseau ou une fabric
compromise, pas contre un accès physique (voir `docs/USB-HARDENING.md`).

## Conséquence à accepter avant d'activer

Dès qu'une image signée tourne, **toute OTA suivante doit être signée par la
même clé**. Perdre la clé privée ne laisse plus que l'USB. Conserver la clé
hors ligne avec une sauvegarde chiffrée.

## Procédure

1. Générer la clé, uniquement sous `private/` (ignoré par Git) :

   ```sh
   mkdir -p private/keys && chmod 700 private/keys
   .local/dedicated/idf-tools/python_env/idf5.5_py3.*_env/bin/python -m espsecure \
       generate_signing_key --version 2 --scheme rsa3072 private/keys/ota-signing.pem
   chmod 600 private/keys/ota-signing.pem
   ```

2. Choisir la première release signée N (la prochaine version) et l'inscrire
   dans `version.cmake` : `set(SIGNED_IMAGES_FROM N)`. À partir de là :
   - `thread_ota.py build` refuse de compiler N ou plus sans `--signing-key` ;
   - `thread_ota.py verify` refuse une image non signée et vérifie la signature
     avec `espsecure verify_signature` ;
   - `tools/ha_ota.py` refuse d'importer une image non signée et contrôle la
     structure du secteur de signature (magic, version RSA, condensat).

3. Compiler et vérifier :

   ```sh
   python3 tools/thread_ota.py build --live --signing-key private/keys/ota-signing.pem
   python3 tools/thread_ota.py verify
   ```

   Le manifeste indique `signed: true` et l'empreinte de la clé publique
   (`signing_public_key_sha256`), jamais la clé privée.

4. Installer N par OTA comme d'habitude. N est accepté par la release non signée
   qui tourne encore ; c'est N qui vérifiera N+1.

## Ce que cela ne couvre pas

- Une image flashée par USB n'est pas vérifiée (le bootloader ne vérifie pas
  la signature dans ce mode). Le Secure Boot matériel le ferait, au prix d'eFuses
  irréversibles : voir `docs/USB-HARDENING.md`.
- Le chiffrement de la flash et de la NVS.
- L'anti-rollback matériel. Le refus logiciel d'une version non supérieure reste
  en place dans `OtaPolicy.h`.
