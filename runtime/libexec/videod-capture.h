/* Capture backend for the fingerprinted n32 SGI video servers. */
typedef unsigned int video_word;
typedef int (*peer_request)(int client, int fd, video_word, video_word);
int capture_start(int, int, const video_word *, peer_request);
int capture_events(int, video_word *);
int capture_mask(int, video_word *);
int capture_wait(int, const video_word *);
int capture_stop(int, int, video_word);
void capture_closed(int);
int evo_start(int, int, video_word, const video_word *, peer_request);
int evo_frame(int, video_word *);
int evo_request(int, int, video_word, video_word *, peer_request);
void evo_closed(int);
