#ifndef _RKNN_MODEL_ZOO_IMAGE_UTILS_H_
#define _RKNN_MODEL_ZOO_IMAGE_UTILS_H_

#include "common.h"

/**
 * @brief Structure for letterbox parameters
 * 
 */
typedef struct {
    int x_pad;      // Horizontal padding
    int y_pad;      // Vertical padding
    float scale;    // Scaling factor
} letterbox_t;

/**
 * @brief Read image file (supports png/jpeg/bmp)
 * 
 * @param path [in] Path to the image file
 * @param image [out] Structure to store the read image data
 * @return int 0 on success, -1 on error
 */
int read_image(const char* path, image_buffer_t* image);

/**
 * @brief Write image file (supports jpg/png)
 * 
 * @param path [in] Path to save the image
 * @param image [in] Image data to write (only supports IMAGE_FORMAT_RGB888)
 * @return int 0 on success, -1 on error
 */
int write_image(const char* path, const image_buffer_t* image);

/**
 * @brief Convert image (resize and pixel format conversion) using CPU
 * 
 * @param src_image [in] Source image
 * @param dst_image [out] Target image
 * @param src_box [in] Crop rectangle on source image
 * @param dst_box [in] Crop rectangle on target image
 * @param color [in] Padding color if dst_box doesn't fill the target image
 * @return int 0 on success, -1 on error
 */
int convert_image(image_buffer_t* src_image, image_buffer_t* dst_image, image_rect_t* src_box, image_rect_t* dst_box, char color);

/**
 * @brief Convert image with letterboxing using CPU
 * 
 * @param src_image [in] Source image
 * @param dst_image [out] Target image
 * @param letterbox [out] Letterbox parameters
 * @param color [in] Fill color for the target image
 * @return int 0 on success, -1 on error
 */
int convert_image_with_letterbox(image_buffer_t* src_image, image_buffer_t* dst_image, letterbox_t* letterbox, char color);

/**
 * @brief Calculate the size of the image based on its format
 * 
 * @param image [in] Image structure
 * @return int Size of the image in bytes
 */
int get_image_size(image_buffer_t* image);

#endif // _RKNN_MODEL_ZOO_IMAGE_UTILS_H_