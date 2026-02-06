
/*
   Haley Lind & Michael Stewart 
   CSCE491 Lab SPI Decoder 

   This program takes in a waveform file from the lab and decodes the SPI transactions that took place.
   It uses the provided waves library to parse the waveform and extract the relevant signals.
   The program identifies the SPI mode (CPOL and CPHA) and then processes the SIP transactions.
*/

/*
 * Copyright 2021 Jason Bakos, Philip Conrad, Charles Daniels
 *
 * Distributed as part of the University of South Carolina CSCE491 course
 * materials. Please do not redistribute without written authorization.
 */

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include "waves.h"

// pretty sure we were instructed to not do this in lecture but i dont remember why ... also i've done it before in other projects so here we are
typedef struct {
	bool active;
	bool header_done;
	bool is_write;
	bool is_stream;
	bool done;
	uint8_t addr;
	uint8_t stream_len;
	uint8_t stream_count;
	uint8_t stream_vals[32];
} transState;

// reset the trans to default values 
static void reset_trans(transState* tx) {
	tx -> active =false;
	tx -> header_done = false;
	tx -> is_write =false;
	tx -> is_stream = false;
	tx -> done = false;
	// tx -> 
	tx -> addr=0;
	tx -> stream_len=0;
	tx -> stream_count=0;
}

static void startTX(transState* tx) {
	reset_trans(tx);
	tx->active = true;
}

static void emitTX(transState* tx) {
	if ((!tx->active) || (!tx->header_done)){
		return; 
	}

	if (!tx->is_stream) {

		if (tx->is_write) {
			printf("WR %02x %02x\n", tx->addr, tx->stream_vals[0]);
		} else 
		{
			printf("RD %02x %02x\n", tx->addr, tx->stream_vals[0]);
		}
	} 
	else 
	{
		// if streaming?
		if (tx->is_write) {
			printf("WR STREAM %02x", tx->addr);
		} else 
		{
			printf("RD STREAM %02x", tx->addr);
		}

		// iterating through stream values and we print them to console 
		for (uint8_t i = 0; i < tx->stream_count; i++) {
			printf(" %02x", tx->stream_vals[i]); // hi stdio :) 
		}

		
		printf("\n");
	}
	tx->done = true;
}

static void txGetByte(transState* tx, uint8_t mosi, uint8_t miso) {
	if (!tx->active || tx->done) {
		return;
	}

	if (!tx->header_done) {
		tx->addr = (mosi >> 2) & 0x3f;
		tx->is_write = ((mosi >> 1) & 0x1) == 1;
		tx->is_stream = (mosi & 0x1) == 1;
		tx->header_done = true;
		return;
	}
	

	/* if streaming */
	if (!tx->is_stream) {
		tx->stream_vals[0] = tx->is_write ? mosi : miso;
		tx->stream_count = 1;
		emitTX(tx);
		return;
	}

	// get that stream length and make sure not 0
	if (tx->stream_len == 0) {
		tx->stream_len = mosi;
		if (tx->stream_len > 32) { // if greater than 32 we gotta do something bout that
			panic("nope! can't do that ... too long\n");
		}
		if (tx->stream_len == 0) {
			emitTX(tx); // if stream length is 0 we emit the transaction immediately since there are no stream bytes to read
		}
		return;
	}

	// if the stream count is less  than the length we're gonna have to basically buffer 
	if (tx->stream_count < tx->stream_len) {
		uint8_t val = tx->is_write ? mosi : miso;
		tx->stream_vals[tx->stream_count++] = val;
		if (tx->stream_count == tx->stream_len) {
			emitTX(tx);
		}
	}
}

int main(int argc, char** argv) {
	UNUSED(argc);
	UNUSED(argv);

	waves* w = parse_file(stdin); // a;ex said this was a pointer to the waves file thing from utils, so, yeah, keeping that  

	float t0 = index2time(w, 0);
	uint32_t cpol = signal_at(w, "cpol", t0) & 0x1; 
	uint32_t cpha = signal_at(w, "cpha", t0) & 0x1;

	bool samp_posEdge = (cpol == cpha); // they  same 
	bool samp_negEdge = !samp_posEdge; // they different


	const float epstime = 0.00001f; 
	float t = t0;


	//** deref the trans state */
	transState tx;
	reset_trans(&tx);

	uint32_t ss_init = signal_at(w,"ss", t0) & 0x1;
	if (ss_init == 0) {
		startTX(&tx);
	}

	uint8_t cur_mosi = 0;   // defaults
	uint8_t cur_miso = 0; 
	uint8_t bit_count = 0;

	while (1) {
		float next_sclk = next_edge(w,"sclk", t, samp_posEdge, samp_negEdge);
		float next_ss = next_edge(w,"ss",t,true,true);

		bool sclk_ok = isfinite(next_sclk);
		bool ss_ok = isfinite(next_ss);

		//**  */
		if (!sclk_ok && !ss_ok) { break; } // if theres no waveform in sight (no next edge) we break out of the loop 

		bool take_sclk = false;
		if (sclk_ok) {
			if (!ss_ok || next_sclk <= next_ss) {
				take_sclk = true;
			}  
		}

		if (take_sclk) {
			float sample_t = next_sclk + epstime;
			if (tx.active && (signal_at(w, "ss", sample_t) & 0x1) == 0) 
			{
				
				uint8_t mosi_bit = signal_at(w, "mosi", sample_t) & 0x1;
				uint8_t miso_bit = signal_at(w, "miso", sample_t) & 0x1;
				cur_mosi =(uint8_t)((cur_mosi<<1) | (mosi_bit));
				cur_miso = (uint8_t)((cur_miso<<1) | miso_bit);
				
				bit_count++;
				if (bit_count == 8) {
					txGetByte(&tx, cur_mosi, cur_miso);
					cur_mosi = 0;
					cur_miso = 0;
					bit_count = 0;
				}
			}
			t = next_sclk + epstime;  // epsilon added so we make sure we are actually going forward in time
		} else {
			
			uint32_t ss_val = signal_at(w, "ss", next_ss + epstime) & 0x1;
			if ((!tx.active && ss_val)==0) {
				startTX(&tx);
				cur_mosi = 0;
				cur_miso = 0;
				bit_count = 0;
			} 

			else if ( (tx.active && ss_val)== 1) {
				reset_trans(&tx);
				cur_mosi = 0;
				
				// cur_mosi -> 0; // no...? 
				cur_miso = 0;
				bit_count = 0;
			}
			t = next_ss + epstime;
		}
	}

	free_waves(w); // recommended by waves.h and alex in l ab
	return 0;
}

/*	 
	 * helper function: check next edge and signal at + accumulate time
	 *	next edge returns time of next edge 
	 * Called basically 24/7	

	 * afer each transaction you make sure no infinity
	
	//while(next_edge() != inf) {
	 
	 if ((cpol == 0) && (cpha == 1)) {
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
	 
	*
}

 Helper function 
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
