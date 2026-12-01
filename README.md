# ocsh — Mini-shell UNIX en C

**ocsh** est un interpréteur de commandes (shell) léger écrit en C (norme C11 / POSIX.1-2008). Il implémente les mécanismes fondamentaux d'un shell UNIX : gestion de processus, tubes de communication, redirections d'entrées/sorties, expansion de variables et commandes internes.

---

## Fonctionnalités

* **Exécution de programmes externes** via `fork()` et `execvp()`, avec recherche automatique dans le `PATH`.
* **Pipelines (`|`)** : chaînage de commandes multiples (jusqu'à 32 commandes par pipeline).
* **Redirections d'E/S** :
  * `< fichier` : redirection de l'entrée standard (`stdin`).
  * `> fichier` : redirection de la sortie standard (`stdout`) avec écrasement.
  * `>> fichier` : redirection de la sortie standard en mode ajout (*append*).
* **Séquences (`;`)** : exécution séquentielle de plusieurs commandes sur une même ligne, avec évaluation dynamique des variables entre chaque commande.
* **Exécution en arrière-plan (`&`)** : lancement de processus détachés (entrée redirigée vers `/dev/null`), affichage du PID et nettoyage automatique des processus zombies avant chaque invite de commande.
* **Gestion des guillemets et échappements** :
  * Guillemets simples (`'...'`) : interprétation strictement littérale.
  * Guillemets doubles (`"..."`) : préservation des espaces avec expansion des variables et support de l'échappement (`\"`, `\\`, `\$`).
  * Caractère d'échappement `\` hors guillemets[cite: 1].
* **Variables et expansion** :
  * `$VAR` : substitution par la valeur de la variable d'environnement.
  * `$?` : code de retour de la dernière commande exécutée.
  * `~` : expansion vers le répertoire personnel (`$HOME`).
* **Gestion des signaux** :
  * `Ctrl-C` (`SIGINT`) et `Ctrl-\` (`SIGQUIT`) ignorés par le shell principal mais transmis aux processus enfants au premier plan.
  * `Ctrl-D` (`EOF`) quitte proprement le shell.
* **Modes interactif et non-interactif** : affichage d'un prompt dynamique (`ocsh:/chemin/actuel$ `) uniquement si l'entrée est un terminal (`isatty`).

---

## Commandes internes (Builtins)

| Commande | Description |
| :--- | :--- |
| `cd [dir \| -]` | Change le répertoire courant (sans argument : va vers `$HOME` ; avec `-` : revient à `$OLDPWD`). |
| `pwd` | Affiche le chemin absolu du répertoire de travail courant. |
| `export VAR=val` | Définit ou met à jour une variable d'environnement. |
| `unset VAR` | Supprime une ou plusieurs variables d'environnement. |
| `help` | Affiche un résumé des commandes internes et des opérateurs supportés. |
| `exit [n]` | Quitte le shell avec le code de sortie `n` (ou le dernier statut `$?` par défaut). |

---

## Compilation et utilisation

### Prérequis
* Compilateur C compatible C11 (`gcc` ou `clang`)
* Système compatible POSIX (Linux, macOS, WSL)

### Compilation
```bash
gcc -Wall -Wextra -std=c11 -o ocsh ocsh.c
```[cite: 1]

### Exécution
```bash
./ocsh
