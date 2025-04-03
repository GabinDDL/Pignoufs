# Pignoufs

## Description

As part of the **M1S2 course "Programmation Système Avancée (Advanced System Programming)"**, we were tasked with developing a file system within a standard user file in C.

The project requirements are stated in the pdf file [projet](projet.pdf) (in French).

The project was developed within 8 weeks.

## Installation

You will need the following dependencies:

- `gcc` compiler
- `make` build system
- `libssl-dev` library (for SHA-1)

To install the project, run the following commands:

```bash
git clone git@moule.informatique.univ-paris-diderot.fr:gdudilli/pignoufs.git
cd pignoufs
make
```

To compile, run the following command:

```bash
make
```

## Usage

To run the program, run the following command:

```bash
./main.exe
```

To run the program with valgrind, run the following command:

```bash
make exec-valgrind
```

## Test

To test the program, run the following command:

```bash
make test
```

To test the program with valgrind, run the following command:

```bash
make test-valgrind
```

## Format

To format the code, you need clang-format, and run the following command:

```bash
make fmt
```

## Utilitaries

To run the utilitaries with args, run the following command:

```bash
make exec-utilitaries ARG="arg1 arg2 ..."
```

## Cinta

Cinta is a test framework designed by Yago Iglesias Vazquez (Informations in cinta files)

## Authors and acknowledgment

This project was developed by a group of students from Université Paris Cité, as part of the M1S1 course "Programmation Système Avancée" (Advanced System Programming). The group members are Gabin Dudillieu and Ines Bentrah.
