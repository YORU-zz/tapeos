package Greet;
use strict;
our @EXPORT = qw(greet);
sub greet {
    my ($who) = @_;
    return "Hello, $who!";
}
1;
