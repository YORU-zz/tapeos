#!/usr/bin/perl
# HELLO.PL - Tiny Perl sample
use strict;
use Greet;
my @a = sort { $b <=> $a } (3, 1, 2);
print greet("TapeOS"), " @a\n";
my $s = "abc123def456";
my @n = $s =~ /(\d+)/g;
print "nums=@n\n";
$s =~ s/\d+/X/g;
print "$s\n";
