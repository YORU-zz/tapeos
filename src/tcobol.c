/* tcobol.c - Tiny COBOL entry point */
#include "tclas.h"
int main(int argc, char **argv)
{
    return tclas_main(MODE_COBOL, argc, argv, run_cobol);
}
