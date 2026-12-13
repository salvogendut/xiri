/* Capture backend for the fingerprinted n32 Indy video server. */
typedef unsigned int video_word;
typedef int (*peer_request)(int, video_word, video_word);
int capture_start(int, int, const video_word *, peer_request);
int capture_events(int, video_word *);
int capture_mask(int, video_word *);
int capture_wait(int, const video_word *);
int capture_stop(int, int, video_word);
void capture_closed(int);
