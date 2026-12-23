/* tfort.c - Tiny FORTRAN entry point */
#include "tclas.h"
int main(int argc, char **argv)
{
    return tclas_main(MODE_FORT, argc, argv, run_fort);
}
