#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/time.h>
#include <unistd.h>

#include <cjson/cJSON.h>
#include <mosquitto.h>

// Source - https://stackoverflow.com/a/44105089
// Posted by baz, modified by community. See post 'Timeline' for change history
// Retrieved 2026-12-07, License - CC BY-SA 3.0
float float_rand( float min, float max )
{
    float scale = rand() / (float) RAND_MAX; /* [0, 1.0] */
    return min + scale * ( max - min );      /* [min, max] */
}


// Source - https://stackoverflow.com/a/17554531
// Posted by theJPster, modified by community. See post 'Timeline' for change history
// Retrieved 2026-12-07, License - CC BY-SA 3.0
unsigned int rand_interval(unsigned int min, unsigned int max)
{
    int r;
    const unsigned int range = 1 + max - min;
    const unsigned int buckets = RAND_MAX / range;
    const unsigned int limit = buckets * range;

    /* Create equal size buckets all in a row, then fire randomly towards
     * the buckets until you land in one of them. All buckets are equally
     * likely. If you land off the end of the line of buckets, try again. */
    do
    {
        r = rand();
    } while (r >= limit);

    return min + (r / buckets);
}

int main(){

	int rc;
	struct mosquitto * mosq;

	mosquitto_lib_init();

	mosq = mosquitto_new("publisher-test", true, NULL);

	rc = mosquitto_connect(mosq, "localhost", 1883, 10);
	if(rc != 0){
		printf("Client could not connect to broker! Error Code: %d\n", rc);
		mosquitto_destroy(mosq);
		return -1;
	}
	printf("We are now connected to the broker!\n");

    for (int i = 0; i < 323; i++) {
        cJSON *root = cJSON_CreateObject();

        struct timeval tv;
        gettimeofday(&tv,NULL);
 
        char dev_id[64];
        sprintf(dev_id, "sensor_0%d", i);
        cJSON_AddStringToObject(root, "device_id", dev_id);
        cJSON_AddNumberToObject(root, "temperature", float_rand(15, 20));
        cJSON_AddNumberToObject(root, "humidity", float_rand(15,22));
        cJSON_AddNumberToObject(root, "battery", rand_interval(0,30));
        cJSON_AddNumberToObject(root, "timestamp", tv.tv_sec);
 
        char *payload = cJSON_Print(root);
        char topic[64];
        sprintf(topic, "iot/devices/%s/telemetry", dev_id);
        printf("%s\n", dev_id);
        printf("%s\n", payload);
        printf("%s\n", topic);

        if (MOSQ_ERR_SUCCESS != mosquitto_publish(mosq, NULL, topic, strlen(payload), payload, 0, false)) {
            printf("failed to sent %d message\n", i);
        }

        cJSON_Delete(root);
        sleep(1);

    }

	mosquitto_disconnect(mosq);
	mosquitto_destroy(mosq);
	mosquitto_lib_cleanup();

	return 0;
}
