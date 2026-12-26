#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <stdlib.h>
#include <linux/input.h>   //触摸屏必须包含的头文件
#include "jpeglib.h"  //必须包含


//LCD设备驱动路径
#define  LCD_PATH   "/dev/fb0"

//LCD内存大小
#define  LCD_MEM    800*480*4

//触摸屏设备驱动路径
#define  TOUCHPAD_PATH   "/dev/input/event0"

//用于记录触摸屏的X轴和Y轴的坐标
int touchpad_x,touchpad_y;

//用于记录触摸屏设备的句柄
int touchpad_fd;


/****************************************************************
 *  filename:待显示的jpg图片的路径
 *  lcd_mp  :LCD内存映射的地址
 *  start_x :jpg图片在LCD上的起点X坐标
 *  start_y :jpg图片在LCD上的起点Y坐标
 ****************************************************************/
int read_JPEG_file (char * filename,unsigned int *lcd_mp,int start_x,int start_y)
{
  /* This struct contains the JPEG decompression parameters and pointers to
   * working space (which is allocated as needed by the JPEG library).
   */
  struct jpeg_decompress_struct cinfo;
  /* We use our private extension JPEG error handler.
   * Note that this struct must live as long as the main JPEG parameter
   * struct, to avoid dangling-pointer problems.
   */
  struct jpeg_error_mgr jerr;

  /* More stuff */
  FILE * infile;		    /* source file */
  unsigned char * buffer;	/* Output row buffer */
  int row_stride;		    /* physical row width in output buffer */

  /* In this example we want to open the input file before doing anything else,
   * so that the setjmp() error recovery below can assume the file is open.
   * VERY IMPORTANT: use "b" option to fopen() if you are on a machine that
   * requires it in order to read binary files.
   */

  if ((infile = fopen(filename, "rb")) == NULL) {
    fprintf(stderr, "can't open %s\n", filename);
    return -1;
  }

  /* Step 1: allocate and initialize JPEG decompression object */

  /* We set up the normal JPEG error routines, then override error_exit. */
  cinfo.err = jpeg_std_error(&jerr);
  
  /* Now we can initialize the JPEG decompression object. */
  jpeg_create_decompress(&cinfo);

  /* Step 2: specify data source (eg, a file) */

  jpeg_stdio_src(&cinfo, infile);

  /* Step 3: read file parameters with jpeg_read_header() */

  jpeg_read_header(&cinfo, TRUE);
  /* We can ignore the return value from jpeg_read_header since
   *   (a) suspension is not possible with the stdio data source, and
   *   (b) we passed TRUE to reject a tables-only JPEG file as an error.
   * See libjpeg.txt for more info.
   */

  /* Step 4: set parameters for decompression */

  /* In this example, we don't need to change any of the defaults set by
   * jpeg_read_header(), so we do nothing here.
   */

  /* Step 5: Start decompressor */

  jpeg_start_decompress(&cinfo);
  /* We can ignore the return value since suspension is not possible
   * with the stdio data source.
   */

  /* We may need to do some setup of our own at this point before reading
   * the data.  After jpeg_start_decompress() we have the correct scaled
   * output image dimensions available, as well as the output colormap
   * if we asked for color quantization.
   * In this example, we need to make an output work buffer of the right size.
   */ 
  
  row_stride = cinfo.output_width * cinfo.output_components;  //计算行缓冲大小

  //申请行缓冲区  采用行缓冲
  buffer = calloc(row_stride,1);

  /* Step 6: while (scan lines remain to be read) */
  /*           jpeg_read_scanlines(...); */

  /* Here we use the library's state variable cinfo.output_scanline as the
   * loop counter, so that we don't have to keep track ourselves.
   */
  while (cinfo.output_scanline < cinfo.output_height) 
  {
    //读取一行解码数据 rgbrgbrgbrgb....
    jpeg_read_scanlines(&cinfo, &buffer, 1);
    
    //转换解码数据并刷新到LCD
    for (size_t x = 0; x < cinfo.output_width; x++)
    {
        unsigned int data = 0;

        data = (buffer[x*3+0]<<16) | (buffer[x*3+1]<<8) | buffer[x*3+2];

        *(lcd_mp+start_y*800+start_x+(cinfo.output_scanline-1)*800+x) = data;
    }
    
  }

  /* Step 7: Finish decompression */

  jpeg_finish_decompress(&cinfo);
  /* We can ignore the return value since suspension is not possible
   * with the stdio data source.
   */

  /* Step 8: Release JPEG decompression object */

  /* This is an important step since it will release a good deal of memory. */
  jpeg_destroy_decompress(&cinfo);

  /* After finish_decompress, we can close the input file.
   * Here we postpone it until after no more JPEG errors are possible,
   * so as to simplify the setjmp error logic above.  (Actually, I don't
   * think that jpeg_destroy can do an error exit, but why assume anything...)
   */
  fclose(infile);
  free(buffer);  /* At this point you may want to check to see whether any corrupt-data
   * warnings occurred (test whether jerr.pub.num_warnings is nonzero).
   */

  /* And we're done! */
  return 0;
}

//获取一次触摸屏坐标
void touchpad_getval(int fd,int *ts_x,int *ts_y)
{
  int cnt = 0;
  //定义一个输入事件的结构体变量
  struct input_event touchpad_event = {0};
  while(1)
  {
      
      //从触摸屏设备中读取数据并写入结构体变量
      read(touchpad_fd,&touchpad_event,sizeof(touchpad_event));

      //分析读取出来的设备数据
      if(touchpad_event.type == EV_ABS && touchpad_event.code == ABS_X)   //说明是触摸屏的X轴
      {
        *ts_x = touchpad_event.value * 800 / 1024;
        cnt++;
      }
      else if(touchpad_event.type == EV_ABS && touchpad_event.code == ABS_Y)//说明是触摸屏的Y轴
      {
        *ts_y = touchpad_event.value * 480 / 600;
        cnt++;
      }

      if(cnt >= 2)
      {
        printf("x = %d,y = %d\n",*ts_x,*ts_y);
        break;
      }
  }

}



int main()
{
  //1.打开LCD设备驱动
  int lcd_fd = open(LCD_PATH,O_RDWR);
  //错误处理
  if(-1 == lcd_fd)
  {
      perror("open lcd device error\r\n");
      return -1;
  }

  //2.对LCD设备文件进行内存映射，目的是提高LCD刷新效率
  unsigned int *lcd_mp = mmap(   
                                  NULL,                       //待申请的内存地址，由kernel自动分配
                                  LCD_MEM,                    //待申请的内存大小
                                  PROT_READ|PROT_WRITE,       //权限是可读可写
                                  MAP_SHARED,                 //共享内存，共享给其他进程
                                  lcd_fd,                     //待映射的文件句柄，前提是要open
                                  0                           //地址偏移，不偏移
                            );

  //3.打开触摸屏
  touchpad_fd = open(TOUCHPAD_PATH,O_RDWR);
  //错误处理
  if(-1 == touchpad_fd)
  {
      perror("open touchpad device error\r\n");
      return -1;
  }
                  
  //3.显示登录界面
  read_JPEG_file ("assets/login.jpg",lcd_mp,0,0);

  while(1)
  {
    //获取坐标
    touchpad_getval(touchpad_fd,&touchpad_x,&touchpad_y);

    //判断坐标
    if(touchpad_x>=275 && touchpad_x<=520 && touchpad_y>=310 && touchpad_y<=340)
    {
      //显示图像
      read_JPEG_file ("assets/demo.jpg",lcd_mp,0,0);
    }

  }
  




  //4.关闭LCD设备文件并解除映射
  close(lcd_fd);
  munmap(lcd_mp,LCD_MEM);
  return 0;
}
    