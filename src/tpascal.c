/* tpascal.c - Tiny Pascal entry point */
#include "tclas.h"
int main(int argc, char **argv)
{
    return tclas_main(MODE_PASCAL, argc, argv, run_pascal);
}
