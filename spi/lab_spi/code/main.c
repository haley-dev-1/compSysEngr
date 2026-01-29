/*
 * Copyright 2021 Jason Bakos, Philip Conrad, Charles Daniels
 *
 * Distributed as part of the University of South Carolina CSCE491 course
 * materials. Please do not redistribute without written authorization.
 */

#include <stdio.h>
#include "waves.h" // signal2index,index2signal

int main(int argc, char** argv) {
	/* This macro silences compiler errors about unused variables. */
	UNUSED(argc);
	UNUSED(argv);

	/* Read the input for the test case into a new waves object. */
	waves* w = parse_file(stdin);

	/* We can use the 'log' function like printf() to record information to
	 * standard error, this way it will not interfere with the data sent to
	 * standard out we wish for grade.sh to interpret as our solution to
	 * the testcase. */
	log("read a waves file with %i signals and %i samples\n", w->nsignals, w->nsamples);
	log("input has these signals:\n");
	for (unsigned int i = 0 ; i < w->nsignals ; i++) {
		// index2signal() lets us get the human-readable name of
		// the signal from its index.
		//
		// w->widths[i] tells us the number of bits in signal i.
		log("\t* %s (%i bits)\n", index2signal(w, i), w->widths[i]);
	}
	
	
	/* 
	 * helper function: check next edge and signal at + accumulate time
	 *	next edge returns time of next edge 
	 * Called basically 24/7	
	*/
	
	/*	
	 * afer each transaction you make sure no infinity
	*/
	
	//while(next_edge() != inf) {
	 
		/* if ((cpol == 0) && (cpha == 1)) {
			log("read rising edge\n");
			
		} else if ( (cpol == 0)&&(cpol == 1) ) {
			log("read falling edge\n");
		} else if ( (cpol == 0)&&(cpol == 1) ) {
			log("read falling edge\n");
		} else if ( (cpol == 1)&&(cpol == 1) {
			log("read rising edge\n");
		} else {
			log("Something is wrong\n");
		}
		
		
	if (next_edge() = inf) {
	log ("we reached end of the waveform - no more spi to decode \n");	
	
	// afer each transaction you make sure no infinity
	next_edge
	free_waves(w);
	 
	*/
	return 0;
}


/* Helper function 
 * **** use next_edge and free_waves **** 
 
 This function is a wrapper around the next_edge_idx() method, which
 automatically looks up the signal and sample indices.
 If no edge is found, then this function returns +Inf.
 * float next_edge(waves* w, char* signal, float after, bool posedge, bool negedge);

 Wrapper around signal_at_idx() which automatically uses signal2index() and
 time2index() to retrieve appropriate indices for the given signal name
 and timestamp
 * uint32_t signal_at(waves* w, char* signal, float time);

 * time2index(waves *w, float time);  

*/
int waveCheck(); 
