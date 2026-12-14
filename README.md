# OCSH – Mini-Shell en langage C

## 1. Présentation du projet

OCSH est un mini-shell développé en langage C sous Linux. Il permet à l'utilisateur d'exécuter des commandes, de gérer des processus et d'utiliser plusieurs fonctionnalités inspirées des shells Unix.

## 2. Objectifs

Les principaux objectifs de ce projet sont :

- Comprendre le fonctionnement d'un shell.
- Créer et gérer des processus.
- Exécuter des commandes système.
- Utiliser les redirections et les pipelines.
- Manipuler les variables d'environnement.
- Gérer les signaux et les processus en arrière-plan.

## 3. Technologies utilisées

- Langage C
- Système d'exploitation Linux (Ubuntu)
- Compilateur GCC
- Makefile

## 4. Fonctionnalités implémentées

### Exécution des commandes
- Création des processus avec `fork()`.
- Exécution des commandes avec `execvp()`.
- Attente des processus avec `waitpid()`.

### Commandes internes (Builtins)
- `go` : changer le répertoire courant.
- `quit` : quitter le shell.
- `pwd` : afficher le répertoire courant.
- `say` : afficher un message.
- `path` : afficher ou modifier le PATH.
- `info` : afficher les informations du projet.
- `past` : afficher l'historique.
- `export` : définir une variable d'environnement.

### Alias
- `list` : équivalent de `ls`.
- `show` : équivalent de `cat`.
- `copy` : équivalent de `cp`.
- `move` : équivalent de `mv`.
- `del` : équivalent de `rm`.
- `newdir` : équivalent de `mkdir`.
- `newfile` : équivalent de `touch`.

### Redirections
- `>` : redirection de sortie.
- `>>` : ajout à la fin d'un fichier.
- `<` : redirection d'entrée.

### Pipelines
- `|` : connecter plusieurs commandes.
- `->` : opérateur alternatif de pipeline.

### Gestion des processus
- Exécution en arrière-plan avec `&`.
- Gestion du signal `SIGCHLD`.
- Récupération des processus terminés.

### Variables
- `$VAR`
- `${VAR}`
- `$?`
- `$!`

### Fichier de configuration
Le shell peut lire automatiquement le fichier `.ocshrc` situé dans le répertoire personnel de l'utilisateur.

## 5. Installation

Installer les outils nécessaires :

```bash
sudo apt update
sudo apt install build-essential
```

Créer un dossier pour le projet :

```bash
mkdir ocsh
cd ocsh
```

Placer les fichiers `ocsh.c` et `Makefile` dans ce dossier.

## 6. Compilation

Pour compiler le projet, exécuter :

```bash
make
```

Ou utiliser directement GCC :

```bash
gcc -Wall -Wextra -std=c11 -g -o ocsh ocsh.c
```

## 7. Exécution

Pour lancer le mini-shell :

```bash
./ocsh
```

L'invite suivante apparaît :

```bash
ocsh>
```

Pour exécuter un fichier de commandes :

```bash
./ocsh fichier_commandes.sh
```

## 8. Exemples d'utilisation

```bash
ocsh> pwd
ocsh> say Bonjour
ocsh> list
ocsh> say Hello > test.txt
ocsh> show test.txt
ocsh> say Bonjour -> wc -c
ocsh> sleep 5 &
ocsh> past
ocsh> quit
```

Exemple avec les variables :

```bash
ocsh> export NOM=Taha
ocsh> say Bonjour $NOM
```

## 9. Structure du projet

```text
ocsh/
│
├── ocsh.c
├── Makefile
└── README.md
```

## 10. Limites connues

Certaines fonctionnalités avancées ne sont pas encore implémentées :

- Les structures conditionnelles `if`, `for` et `while`.
- La substitution de commandes `$(...)` et les backticks.
- La gestion avancée des tâches avec `jobs`, `fg` et `bg`.
- La sauvegarde permanente de l'historique.
- La complétion automatique.
- L'exécution de plusieurs commandes séparées par `;`.

## 11. Conclusion

Ce projet permet de mettre en pratique les principales notions des systèmes d'exploitation, notamment la création des processus, l'exécution des commandes, les communications par pipes, les redirections et la gestion des signaux.

OCSH constitue une première version pédagogique d'un mini-shell sous Linux qui peut être améliorée avec l'ajout de fonctionnalités avancées.
