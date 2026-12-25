package main

import "fmt"

func worker(id int, jobs chan int, done chan bool) {
	for j := range jobs {
		fmt.Println("worker", id, "job", j)
	}
	done <- true
}

func main() {
	fmt.Println("hello from Tiny Go")
	jobs := make(chan int, 3)
	done := make(chan bool)
	go worker(1, jobs, done)
	for i := 1; i <= 3; i++ {
		jobs <- i
	}
	close(jobs)
	<-done
	s := []int{3, 1, 2}
	s = append(s, 4)
	fmt.Println(s)
}
