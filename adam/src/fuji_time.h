typedef struct
{
	unsigned char century, // Century
		year,			   // Year
		month,			   // Month
		day,			   // Day
		hour,			   // Hour
		minute,			   // Minute
		second;			   // Second
} FUJI_TIME;


typedef struct
{
	unsigned char cmd;
	unsigned short mode;
	unsigned char trans;
	unsigned char url[MAX_URL];
} FUJI_CMD;


typedef unsigned long long FUJI_SECONDS;

#define FUJI_DEV (0x0F)
#define ACK		 (0x80)

int io_time(FUJI_TIME *time);
static unsigned char is_leap_year(unsigned int year);
static FUJI_SECONDS fuji_time_to_seconds(const FUJI_TIME *t);
FUJI_SECONDS fuji_time_difference(const FUJI_TIME *a, const FUJI_TIME *b);
FUJI_SECONDS fuji_time_elapsed( FUJI_TIME *current, FUJI_TIME *start);