// usmfilm: plays the films of the game (Bink files) with FFmpeg. Small C interface, the same for Windows and Linux.
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
typedef struct{AVFormatContext*f;AVCodecContext*v,*a;int vi,ai,eof,sent;struct SwsContext*s;SwrContext*r;AVFrame*fr;AVPacket*p;uint8_t*pcm;int pn,pc;}FILM;
API void film_close(FILM*q){if(!q)return;sws_freeContext(q->s);swr_free(&q->r);avcodec_free_context(&q->v);avcodec_free_context(&q->a);av_frame_free(&q->fr);av_packet_free(&q->p);avformat_close_input(&q->f);free(q->pcm);free(q);}
static AVCodecContext*dec(FILM*q,int type,int*i){*i=av_find_best_stream(q->f,type,-1,-1,0,0);if(*i<0)return 0;AVCodecParameters*p=q->f->streams[*i]->codecpar;const AVCodec*k=avcodec_find_decoder(p->codec_id);if(!k)return 0;AVCodecContext*c=avcodec_alloc_context3(k);avcodec_parameters_to_context(c,p);c->thread_count=1;if(p->codec_id==AV_CODEC_ID_H264){c->thread_count=4;c->thread_type=FF_THREAD_FRAME;}if(avcodec_open2(c,k,0)<0)avcodec_free_context(&c);return c;}
// info: width, height, frames, frames per second * 1000, sample rate (0 = silent), channels of the output (2)
API FILM*film_open(const char*path,int*info){av_log_set_level(AV_LOG_QUIET);FILM*q=calloc(1,sizeof*q);if(avformat_open_input(&q->f,path,0,0)<0){free(q);return 0;}avformat_find_stream_info(q->f,0);q->v=dec(q,AVMEDIA_TYPE_VIDEO,&q->vi);if(!q->v){film_close(q);return 0;}q->a=dec(q,AVMEDIA_TYPE_AUDIO,&q->ai);q->fr=av_frame_alloc();q->p=av_packet_alloc();
 AVStream*s=q->f->streams[q->vi];info[0]=q->v->width;info[1]=q->v->height;info[2]=s->nb_frames>0?(int)s->nb_frames:(int)s->duration;AVRational r=s->avg_frame_rate.num?s->avg_frame_rate:s->r_frame_rate;info[3]=(int)(1000.0*r.num/(r.den?r.den:1)+.5);info[4]=q->a?q->a->sample_rate:0;info[5]=2;return q;}
static void sound(FILM*q){while(avcodec_receive_frame(q->a,q->fr)>=0){if(!q->r){AVChannelLayout o=AV_CHANNEL_LAYOUT_STEREO;swr_alloc_set_opts2(&q->r,&o,AV_SAMPLE_FMT_S16,q->a->sample_rate,&q->fr->ch_layout,q->fr->format,q->fr->sample_rate,0,0);swr_init(q->r);}
  int n=q->fr->nb_samples+256;if(q->pn+n*4>q->pc){q->pc=(q->pn+n*4)*2;q->pcm=realloc(q->pcm,q->pc);}uint8_t*o=q->pcm+q->pn;int k=swr_convert(q->r,&o,n,(const uint8_t**)q->fr->extended_data,q->fr->nb_samples);if(k>0)q->pn+=k*4;av_frame_unref(q->fr);}}
// decodes the next picture (32 bit BGRX) into dst; 1 = picture, 0 = end
API int film_next(FILM*q,uint8_t*dst,int pitch){for(;;){int e=avcodec_receive_frame(q->v,q->fr);if(e>=0){if(dst){q->s=sws_getCachedContext(q->s,q->fr->width,q->fr->height,q->fr->format,q->fr->width,q->fr->height,AV_PIX_FMT_BGR0,(q->fr->colorspace==AVCOL_SPC_BT709?SWS_BILINEAR:SWS_POINT)|SWS_ACCURATE_RND,0,0,0);if(q->fr->colorspace==AVCOL_SPC_BT709)sws_setColorspaceDetails(q->s,sws_getCoefficients(SWS_CS_ITU709),q->fr->color_range==AVCOL_RANGE_JPEG,sws_getCoefficients(SWS_CS_DEFAULT),1,0,1<<16,1<<16);uint8_t*d[4]={dst};int l[4]={pitch};sws_scale(q->s,(const uint8_t*const*)q->fr->data,q->fr->linesize,0,q->fr->height,d,l);}av_frame_unref(q->fr);return 1;}
  if(e!=AVERROR(EAGAIN)||q->sent)return 0;if(av_read_frame(q->f,q->p)<0){avcodec_send_packet(q->v,0);q->sent=1;continue;}
  if(q->p->stream_index==q->vi)avcodec_send_packet(q->v,q->p);else if(q->a&&q->p->stream_index==q->ai){avcodec_send_packet(q->a,q->p);sound(q);}av_packet_unref(q->p);}}
// sound decoded so far: 16 bit stereo, returns bytes
API int film_sound(FILM*q,void*dst,int max){int n=q->pn<max?q->pn:max;n&=~3;memcpy(dst,q->pcm,n);q->pn-=n;memmove(q->pcm,q->pcm+n,q->pn);return n;}
