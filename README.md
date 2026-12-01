# ocsh — Mini-shell UNIX en C

**ocsh** est un interpréteur de commandes (shell) léger écrit en C (norme C11 / POSIX.1-2008)[cite: 1]. Il implémente les mécanismes fondamentaux d'un shell UNIX : gestion de processus, tubes de communication, redirections d'entrées/sorties, expansion de variables et commandes internes[cite: 1].

---

## Fonctionnalités

* **Exécution de programmes externes** via `fork()` et `execvp()`, avec recherche automatique dans le `PATH`[cite: 1].
* **Pipelines (`|`)** : chaînage de commandes multiples (jusqu'à 32 commandes par pipeline)[cite: 1].
* **Redirections d'E/S** :
  * `< fichier` : redirection de l'entrée standard (`stdin`)[cite: 1].
  * `> fichier` : redirection de la sortie standard (`stdout`) avec écrasement[cite: 1].
  * `>> fichier` : redirection de la sortie standard en mode ajout (*append*)[cite: 1].
* **Séquences (`;`)** : exécution séquentielle de plusieurs commandes sur une même ligne, avec évaluation dynamique des variables entre chaque commande[cite: 1].
* **Exécution en arrière-plan (`&`)** : lancement de processus détachés (entrée redirigée vers `/dev/null`), affichage du PID et nettoyage automatique des processus zombies avant chaque invite de commande[cite: 1].
* **Gestion des guillemets et échappements** :
  * Guillemets simples (`'...'`) : interprétation strictement littérale[cite: 1].
  * Guillemets doubles (`"..."`) : préservation des espaces avec expansion des variables et support de l'échappement (`\"`, `\\`, `\$`)[cite: 1].
  * Caractère d'échappement `\` hors guillemets[cite: 1].
* **Variables et expansion** :
  * `$VAR` : substitution par la valeur de la variable d'environnement[cite: 1].
  * `$?` : code de retour de la dernière commande exécutée[cite: 1].
  * `~` : expansion vers le répertoire personnel (`$HOME`)[cite: 1].
* **Gestion des signaux** :
  * `Ctrl-C` (`SIGINT`) et `Ctrl-\` (`SIGQUIT`) ignorés par le shell principal mais transmis aux processus enfants au premier plan[cite: 1].
  * `Ctrl-D` (`EOF`) quitte proprement le shell[cite: 1].
* **Modes interactif et non-interactif** : affichage d'un prompt dynamique (`ocsh:/chemin/actuel$ `) uniquement si l'entrée est un terminal (`isatty`)[cite: 1].

---

## Commandes internes (Builtins)

| Commande | Description |
| :--- | :--- |
| `cd [dir \| -]` | Change le répertoire courant (sans argument : va vers `$HOME` ; avec `-` : revient à `$OLDPWD`)[cite: 1]. |
| `pwd` | Affiche le chemin absolu du répertoire de travail courant[cite: 1]. |
| `export VAR=val` | Définit ou met à jour une variable d'environnement[cite: 1]. |
| `unset VAR` | Supprime une ou plusieurs variables d'environnement[cite: 1]. |
| `help` | Affiche un résumé des commandes internes et des opérateurs supportés[cite: 1]. |
| `exit [n]` | Quitte le shell avec le code de sortie `n` (ou le dernier statut `$?` par défaut)[cite: 1]. |

---

## Compilation et utilisation

### Prérequis
* Compilateur C compatible C11 (`gcc` ou `clang`)[cite: 1]
* Système compatible POSIX (Linux, macOS, WSL)[cite: 1]

### Compilation
```bash
gcc -Wall -Wextra -std=c11 -o ocsh ocsh.c
```[cite: 1]

### Exécution
```bash
./ocsh
