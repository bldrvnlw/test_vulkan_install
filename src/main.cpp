
#include <iostream>
#include <memory>
#include <vector>
#include "testapp_config.h"
#ifdef USE_VULKAN_KOMPUTE  
    #include <kompute/Kompute.hpp>
    #include <shader.hpp>
#endif


int
main()
{
  auto A = std::vector<float>{ 2.0, 4.0, 6.0 };
  auto B = std::vector<float>{ 0.0, 1.0, 2.0 };
  auto C = std::vector<float>(3, 0.0);
  unsigned int num_comp = 4;
  unsigned int img_width = 3;
  unsigned int img_height = 3;
  unsigned int img_width_padded = 8;
  unsigned int img_padding = img_width_padded - img_width;
  // Add a 3x3 single component image to the test - pad ad directed by img_padding
  std::vector<float> vec;
  for (auto i = 0; i < img_width * img_height; ++i) {
      for (auto j = 0; j < num_comp; ++j) // 4 component values
          vec.push_back(float(i));
      // Are we at the end of a row
      if (i % img_width == img_width - 1) {
          // pad as necessary
          for (auto k = 0; k < img_padding; ++k) {
              for (auto j = 0; j < num_comp; ++j)
                  vec.push_back(0.0);
          }
      }
  }
  for (auto f : vec)
      std::cout << f << ' ';

#ifdef USE_VULKAN_KOMPUTE    
    kp::Manager mgr;

    auto tensorInA = mgr.tensor(A);
    auto tensorInB = mgr.tensor(B);
    auto tensorOut = mgr.tensor(C);
    
    // Add a 3x3 single component image to the test
    //std::vector<float> vec{ 0,1,2,3,4,5,6,7,8 };
    //auto image = mgr.image(vec, 3, 3, 1); // reshape to 8x3 - single channel


    std::cout << std::endl;
    auto image = mgr.image(vec, 8, 3, 4); // reshape to 8x3x4 - four channel

    const std::vector<std::shared_ptr<kp::Memory>> params = { image, 
                                                              tensorInA,
                                                              tensorInB,
                                                              tensorOut };

    const auto shader = std::vector<uint32_t>(
      shader::SHADER_COMP_SPV.begin(), shader::SHADER_COMP_SPV.end());
    // Workgroup size defaults to param[0].size,1,1
    std::shared_ptr<kp::Algorithm> algo = mgr.algorithm(params, shader, {3,1,1});

    mgr.sequence()
      ->record<kp::OpSyncDevice>(params)
      ->record<kp::OpAlgoDispatch>(algo)
      ->record<kp::OpSyncLocal>(params)
      ->eval();

    // prints "Output {  9  16  27  }"
    std::cout << "GPU Vulkan Output: {  ";
    for (const float& elem : tensorOut->vector()) {
        std::cout << elem << "  ";
    }
    std::cout << "}" << std::endl;

    if (tensorOut->vector() != std::vector<float>{ 9, 16, 27 }) {
        throw std::runtime_error("Result does not match");
    }
#else
    std::cout << "Vulkan kompute not enabled" << std::endl;
    for (auto i = 0; i < A.size(); i++) {
        C[i] = A[i] * B[i];
    }
    auto row_stride = img_width_padded * num_comp;
    for (auto i = 0; i < 3; ++i) {
        auto sum = vec[num_comp *i] + vec[num_comp *i + row_stride] + vec[num_comp *i + row_stride * 2];
        C[i] += sum;
    }
    std::cout << "CPU Output: {  ";
    for (const float& elem : C) {
        std::cout << elem << "  ";
    }
    std::cout << "}" << std::endl;  
#endif
    return 0;
}