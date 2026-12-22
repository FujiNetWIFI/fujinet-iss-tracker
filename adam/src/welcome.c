/** 
 * iss-tracker
 *
 * based on Bill Kendrick's Atari version
 *
 * @author thomas cherryhomes
 * @email thom dot cherryhomes at gmail dot com
 * @license gpl v. 3, see LICENSE.md for details
 */

#include "welcome.h"
#include "display.h"
#include "fujinet-fuji.h"


State welcome(void)
{
  display_welcome();
  return FETCH;
}
