# Intervention USB groupée : partitions, NVS et protection physique

Ce document prépare une intervention qui **ne peut pas se faire par OTA** : la
table de partitions, le bootloader et les eFuses ne sont pas mis à jour par une
image Matter. Rien ici n'est exécuté par les outils du dépôt. Aucun essai
matériel de cette procédure n'a été réalisé.

## Pourquoi

| Constat actuel | Risque |
| --- | --- |
| NVS de 20 Ko (`0x5000`, dont une page réservée au ramasse-miettes) | Fabrics multiples (HA + Apple/Google), ACL, clés de groupe, dataset Thread et reprise de session peuvent remplir la NVS : échec d'appairage ou d'écriture de compteurs. |
| NVS et flash en clair | Un `esptool read_flash` par USB révèle la **clé réseau Thread du logement** (tous les appareils Thread, serrures comprises), la clé privée NOC du nœud et le PIN d'appairage. |
| Partition `coredump` en flash | Un panic copie la RAM en clair, y compris d'éventuels secrets de session. |
| Pas de Secure Boot | Une image flashée par USB n'est pas vérifiée. |

L'attaquant visé ici a un accès physique au ventilateur. Dans un logement, c'est
surtout le cas lors d'une **revente, d'un don ou d'une mise au rebut** : dans tous
les cas, retirer d'abord le nœud de HA puis exécuter `esptool.py erase_flash`.

## Niveau A, recommandé : nouvelle table, sans eFuse

Réversible, conserve la récupération USB et **conserve l'appairage** : la NVS
garde son offset `0x9000`, et des pages ajoutées vides sont simplement libres.

| Partition | Offset | Taille | Changement |
| --- | ---: | ---: | --- |
| nvs | `0x9000` | `0x10000` | 20 Ko → 64 Ko |
| otadata | `0x19000` | `0x2000` | déplacé |
| nvs_keys | `0x1b000` | `0x1000` | réservé au niveau B, flag `encrypted` |
| app0 | `0x20000` | `0x1f0000` | déplacé, même taille |
| app1 | `0x210000` | `0x1f0000` | déplacé, même taille |
| coredump | supprimée | | plus de RAM écrite en clair |

Conséquences à traiter dans le dépôt avant l'intervention (nouvelle release) :
`partitions.csv`, `thread_ota.read_partition_table`, `tools/ota_migration_plan.py`
et les tests qui figent l'ancienne table ; `CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH`
désactivé. Une image compilée pour cette table ne doit **jamais** être envoyée
par OTA à une unité qui a encore l'ancienne table : il faut changer de
`DEVICE_PRODUCT_ID` ou de plage `-mi` pour qu'elle soit refusée.

Procédure USB (secteur coupé, USB seule source, comme dans `USB-RECOVERY.txt`) :

1. `read_flash 0 0x400000` complet, conservé sous `private/` (il contient des
   secrets : le chiffrer).
2. Écrire la nouvelle table à `0x8000` et l'application à `0x20000`. **Effacer
   `0xe000`–`0x1c000`** : extension de la NVS (qui contient aujourd'hui l'ancien
   otadata et le début d'app0 : des pages non vierges y seraient lues comme une
   NVS corrompue), nouvel otadata vierge (démarrage sur app0) et `nvs_keys`.
   Ne pas toucher à `0x9000`–`0xe000`.
3. Démarrer, vérifier dans HA que le nœud répond sans réappairage, puis lire les
   diagnostics.

## Niveau B, optionnel : protection physique, eFuses irréversibles

À n'envisager qu'en acceptant le XIAO comme consommable.

- **Secure Boot v2** (RSA-3072, même clé que `SIGNING.md`) : le bootloader
  vérifie toute image, y compris par USB.
- **Chiffrement de la flash en mode Release** : la flash lue par USB est
  inexploitable ; le flash USB en clair est désactivé, JTAG aussi.
- **Chiffrement NVS** avec la partition `nvs_keys` : protège la clé Thread, la NOC
  et le PIN.

Conséquences : plus de récupération USB en clair (seule l'OTA signée met à jour
l'appareil ; une brique implique de changer le XIAO), **réappairage obligatoire**
(la NVS en clair existante n'est pas lisible une fois chiffrée), perte de la clé de
signature = plus aucune mise à jour.

Variante intermédiaire : chiffrement NVS protégé par HMAC
(`CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC`, un seul bloc eFuse, sans chiffrement
flash). Il protège contre une simple lecture du flash, mais pas contre un
attaquant qui flashe un programme utilisant la clé HMAC : à n'adopter qu'avec
le Secure Boot.

## Matériel, à faire pendant la même intervention

Voir la section « Protection de l'alimentation » de `docs/HARDWARE.md` : fusible
d'entrée et varistance pour le HLK-PM01, distances d'isolement et boîtier.
