#include "constants.h"
#include "fuji_time.h"

int io_time(FUJI_TIME *time)
{
	FUJI_CMD oc;
	unsigned char response[1024];

	unsigned char r = 0;

	oc.cmd = 0xD2; // Get Time

	// request time
	if (eos_write_character_device(FUJI_DEV, (unsigned char *)oc, (unsigned short)sizeof(oc)) != ACK)
	{
		return 1; // could not open
	}

	r = eos_read_character_device(FUJI_DEV, response, (unsigned short)sizeof(response));
	if (r != ACK)
	{
		return 3; // did not get result
	}

	memcpy(time, response, sizeof(time));
	return 0;
}


static unsigned char is_leap_year(unsigned int year)
{
    return (year % 4 == 0 &&
           (year % 100 != 0 || year % 400 == 0));
}

static FUJI_SECONDS fuji_time_to_seconds(const FUJI_TIME *t)
{
    unsigned long long year = (t->century * 100ULL) + t->year;
    unsigned long long month = t->month;

    // Adjust year for January and February
    year -= (month <= 2);

    // Days in complete years, including leap years
    unsigned long long days =
        year * 365ULL +
        year / 4ULL -
        year / 100ULL +
        year / 400ULL;

    // Days in previous months
    days += (367ULL * month - 362ULL) / 12ULL;

    // Adjust for leap years and February
    if (month > 2)
        days -= is_leap_year((unsigned int)(year + (month <= 2))) ? 1ULL : 2ULL;

    days += t->day - 1ULL;

    return days * 86400ULL +
           t->hour * 3600ULL +
           t->minute * 60ULL +
           t->second;
}


// Calculate absolute difference in seconds
FUJI_SECONDS fuji_time_difference(const FUJI_TIME *a,
                                  const FUJI_TIME *b)
{
    FUJI_SECONDS sa = fuji_time_to_seconds(a);
    FUJI_SECONDS sb = fuji_time_to_seconds(b);

    return (sa >= sb) ? (sa - sb) : (sb - sa);
}

FUJI_SECONDS fuji_time_elapsed( FUJI_TIME *current, FUJI_TIME *start)
{
	io_time(current);

	return fuji_time_difference(current, start);
}
