#ifndef CONTAINER_VERIFICATION_H
#define CONTAINER_VERIFICATION_H

/**
 * Vérifie si le conteneur est valide en faisant plusieurs vérifications comme
 * la vérification de SHA-1 ou du type des blocs
 *
 * Renvoie EXIT_FAILURE si ne réussis pas
 */
int verify_container(int fd);

#endif // CONTAINER_VERIFICATION_H
